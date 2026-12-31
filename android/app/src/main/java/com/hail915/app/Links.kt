package com.hail915.app

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.*
import android.content.*
import android.os.*
import android.util.Log
import java.net.InetSocketAddress
import java.net.Socket
import java.util.UUID
import java.util.concurrent.LinkedBlockingQueue
import kotlin.concurrent.thread

/** Carries bytes to and from one Hail. Everything it reports arrives on the main thread. */
interface Link { fun send(b: ByteArray); fun close() }
interface LinkEvents { fun ready(); fun bytes(b: ByteArray); fun lost(why: Lost); fun pairing() }
enum class Lost { GONE, NOT_PAIRED, NO_PERMISSION, BLUETOOTH_OFF }

private val SERVICE = UUID.fromString("7d0a9150-6f1c-4c7e-9a43-2f1e5b9c7a10")
private val TO_HAIL = UUID.fromString("7d0a9151-6f1c-4c7e-9a43-2f1e5b9c7a10")
private val FROM_HAIL = UUID.fromString("7d0a9152-6f1c-4c7e-9a43-2f1e5b9c7a10")
private val SUBSCRIBE = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

fun adapter(c: Context): BluetoothAdapter? = c.getSystemService(BluetoothManager::class.java)?.adapter

@SuppressLint("MissingPermission")   // the screens ask first; without permission the calls below throw and we report it
class BleLink(private val c: Context, private val device: BluetoothDevice, patient: Boolean, private val on: LinkEvents) : Link {
    private val main = Handler(Looper.getMainLooper()); private var gatt: BluetoothGatt? = null; private var room = 20; private var up = false; private var over = false
    private val waiting = ArrayDeque<ByteArray>(); private var writing = false; private var triedPairing = false
    private val bonds = object : BroadcastReceiver() {
        @Suppress("DEPRECATION") override fun onReceive(x: Context, i: Intent) {
            val d: BluetoothDevice? = i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE); if (d?.address != device.address || over) return
            when (i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, 0)) {
                BluetoothDevice.BOND_BONDING -> on.pairing()
                BluetoothDevice.BOND_BONDED -> main.postDelayed({ if (!over) gatt?.let { start(it) } }, 300)
                BluetoothDevice.BOND_NONE -> end(Lost.NOT_PAIRED)
            }
        }
    }
    init {
        val f = IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
        if (Build.VERSION.SDK_INT >= 33) c.registerReceiver(bonds, f, Context.RECEIVER_EXPORTED) else c.registerReceiver(bonds, f)
        // patient: the phone keeps looking by itself for as long as it takes, using little power
        gatt = device.connectGatt(c, patient, Callback(), BluetoothDevice.TRANSPORT_LE)
        if (gatt == null) main.post { end(Lost.GONE) }
        if (!patient) main.postDelayed({ if (!up && device.bondState != BluetoothDevice.BOND_BONDING && !begun) end(Lost.GONE) }, 20000)
    }
    private var begun = false
    private fun start(g: BluetoothGatt) { if (begun) return; begun = true; if (!g.requestMtu(517)) g.discoverServices()
        // some phones now and then never answer one of these steps: start over instead of waiting for ever
        main.postDelayed({ onMain { if (!up && device.bondState != BluetoothDevice.BOND_BONDING) end(Lost.GONE) } }, 20000) }
    private fun end(why: Lost) { if (over) return; close(); on.lost(why) }
    private fun onMain(f: () -> Unit) { main.post { if (!over) try { f() } catch (e: SecurityException) { end(Lost.NO_PERMISSION) } } }

    private inner class Callback : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, state: Int) = onMain {
            Log.i("Hail", "connection $state, status $status")
            if (state == BluetoothProfile.STATE_CONNECTED) when (device.bondState) {
                BluetoothDevice.BOND_BONDED -> start(g)
                BluetoothDevice.BOND_NONE -> { triedPairing = true; on.pairing(); if (!device.createBond()) end(Lost.NOT_PAIRED) }
                else -> on.pairing()
            } else if (state == BluetoothProfile.STATE_DISCONNECTED) end(if (triedPairing && !begun || status == 5 || status == 137) Lost.NOT_PAIRED else Lost.GONE)
        }
        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) = onMain { if (status == 0) room = (mtu - 3).coerceIn(20, 512); g.discoverServices() }
        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) = onMain {
            val ch = g.getService(SERVICE)?.getCharacteristic(FROM_HAIL); val d = ch?.getDescriptor(SUBSCRIBE)
            if (d == null) { end(Lost.GONE); return@onMain }
            g.setCharacteristicNotification(ch, true)
            if (Build.VERSION.SDK_INT >= 33) g.writeDescriptor(d, BluetoothGattDescriptor.ENABLE_INDICATION_VALUE)
            else @Suppress("DEPRECATION") { d.value = BluetoothGattDescriptor.ENABLE_INDICATION_VALUE; g.writeDescriptor(d) }
        }
        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) = onMain {
            if (status == 0) { up = true; on.ready(); next() } else end(if (status == 5 || status == 8 || status == 15 || status == 137) Lost.NOT_PAIRED else Lost.GONE)
        }
        override fun onCharacteristicChanged(g: BluetoothGatt, ch: BluetoothGattCharacteristic, value: ByteArray) = onMain { on.bytes(value) }
        @Deprecated("older Android") @Suppress("DEPRECATION") override fun onCharacteristicChanged(g: BluetoothGatt, ch: BluetoothGattCharacteristic) { if (Build.VERSION.SDK_INT < 33) { val v = ch.value.copyOf(); onMain { on.bytes(v) } } }
        override fun onCharacteristicWrite(g: BluetoothGatt, ch: BluetoothGattCharacteristic, status: Int) = onMain { writing = false; if (status == 0) next() else end(Lost.GONE) }
    }
    override fun send(b: ByteArray) { var at = 0; while (at < b.size) { val n = minOf(room, b.size - at); waiting += b.copyOfRange(at, at + n); at += n }; onMain { next() } }
    private fun next() {
        if (!up || writing || waiting.isEmpty()) return
        val g = gatt ?: return; val ch = g.getService(SERVICE)?.getCharacteristic(TO_HAIL) ?: return; val b = waiting.first()
        val ok = if (Build.VERSION.SDK_INT >= 33) g.writeCharacteristic(ch, b, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT) == BluetoothStatusCodes.SUCCESS
        else @Suppress("DEPRECATION") { ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT; ch.value = b; g.writeCharacteristic(ch) }
        if (ok) { writing = true; waiting.removeFirst() } else main.postDelayed({ if (!over) onMain { next() } }, 50)     // the phone is still busy with something else
    }
    override fun close() {
        if (over) return; over = true; main.removeCallbacksAndMessages(null); runCatching { c.unregisterReceiver(bonds) }
        runCatching { gatt?.disconnect(); gatt?.close() }; gatt = null
    }
}

/** Test builds only: the simulated Hail in firmware/test/fake_hail.cpp. */
class NetLink(host: String, port: Int, private val on: LinkEvents) : Link {
    private val main = Handler(Looper.getMainLooper()); private val socket = Socket(); private val out = LinkedBlockingQueue<ByteArray>(); @Volatile private var over = false
    init {
        thread {
            try {
                socket.connect(InetSocketAddress(host, port), 5000); socket.tcpNoDelay = true; main.post { if (!over) on.ready() }
                thread { try { while (!over) socket.getOutputStream().write(out.take()) } catch (_: Exception) {} }
                val b = ByteArray(512); while (true) { val n = socket.getInputStream().read(b); if (n < 0) break; val v = b.copyOf(n); main.post { if (!over) on.bytes(v) } }
            } catch (_: Exception) {}
            main.post { if (!over) { close(); on.lost(Lost.GONE) } }
        }
    }
    override fun send(b: ByteArray) { out.put(b) }
    override fun close() { over = true; thread { runCatching { socket.close() } }; out.offer(ByteArray(0)) }
}

data class Found(val address: String, val name: String, val rssi: Int)

/** Looks for Hails that are switched on nearby. */
@SuppressLint("MissingPermission")
class Finder(private val c: Context, private val on: (List<Found>) -> Unit, private val failed: () -> Unit) {
    private val found = LinkedHashMap<String, Found>()
    private val callback = object : ScanCallback() {
        override fun onScanResult(type: Int, r: ScanResult) { found[r.device.address] = Found(r.device.address, r.scanRecord?.deviceName ?: found[r.device.address]?.name ?: "Hail", r.rssi); on(found.values.sortedByDescending { it.rssi }) }
        override fun onScanFailed(code: Int) = failed()
    }
    fun start(): Boolean = try {
        val s = adapter(c)?.takeIf { it.isEnabled }?.bluetoothLeScanner
        s?.startScan(listOf(ScanFilter.Builder().setServiceUuid(ParcelUuid(SERVICE)).build()), ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), callback); s != null
    } catch (_: SecurityException) { false }
    fun stop() { runCatching { adapter(c)?.bluetoothLeScanner?.stopScan(callback) } }
}
