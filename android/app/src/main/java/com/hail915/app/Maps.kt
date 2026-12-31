package com.hail915.app

import android.annotation.SuppressLint
import android.content.Context
import android.net.*
import android.net.wifi.WifiManager
import android.net.wifi.WifiNetworkSpecifier
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import androidx.annotation.RequiresApi
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import org.json.JSONArray
import org.json.JSONObject
import java.io.*
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.*
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

/** A map on this phone, ready for the Hail. sent counts the tiles the Hail has confirmed. half: taking it off the Hail was begun but not finished. older: made again here, and the Hail still has tiles from before. */
data class SavedMap(val id: String, val name: String, val box: Area, val zoom: Int, val layers: Set<Layer>, val tiles: Int, val bytes: Long, val made: Long, val sent: Int = 0, val half: Boolean = false, val older: Boolean = false) { val done get() = sent >= tiles && !half; val onHail get() = sent > 0 || half || older }
data class Work(val title: String, val detail: String, val part: Float?)
/** What the Hail says about its Wi-Fi for maps. */
data class HailWifi(val state: Int, val port: Int, val key: String, val freeMB: Long, val name: String, val pass: String)

/** Makes maps and brings them to the Hail. One job at a time, and it goes on when the page is closed. */
object Maps {
    var list by mutableStateOf<List<SavedMap>>(emptyList()); private set
    var work by mutableStateOf<Work?>(null); private set
    var tracks by mutableStateOf<List<String>>(emptyList()); private set
    var said by mutableStateOf<String?>(null)
    private lateinit var app: Context; private val main = Handler(Looper.getMainLooper()); @Volatile private var going = false
    private val dir get() = File(app.filesDir, "maps").apply { mkdirs() }; private val own get() = File(app.filesDir, "tracks").apply { mkdirs() }
    private fun info(id: String) = File(dir, "$id.json"); private fun data(id: String) = File(dir, "$id.tiles")

    fun begin(c: Context) { app = c.applicationContext; list = dir.listFiles().orEmpty().filter { it.name.endsWith(".json") }.mapNotNull { f -> runCatching { load(JSONObject(f.readText())) }.getOrNull() }.filter { data(it.id).exists() }.sortedByDescending { it.made }; look() }
    private fun look() { tracks = own.list().orEmpty().sorted() }
    private fun load(o: JSONObject) = SavedMap(o.getString("id"), o.getString("name"), o.getJSONArray("box").let { Area(it.getDouble(0), it.getDouble(1), it.getDouble(2), it.getDouble(3)) }, o.getInt("zoom"), o.getJSONArray("layers").let { a -> (0 until a.length()).mapNotNull { i -> Layer.entries.firstOrNull { it.name == a.getString(i) } }.toSet() }, o.getInt("tiles"), o.getLong("bytes"), o.getLong("made"), o.getInt("sent"), o.optBoolean("half"), o.optBoolean("older"))
    private fun save(m: SavedMap) { val t = File(dir, "${m.id}.new"); t.writeText(JSONObject().put("id", m.id).put("name", m.name).put("box", JSONArray(listOf(m.box.south, m.box.west, m.box.north, m.box.east))).put("zoom", m.zoom).put("layers", JSONArray(m.layers.map { it.name })).put("tiles", m.tiles).put("bytes", m.bytes).put("made", m.made).put("sent", m.sent).put("half", m.half).put("older", m.older).toString()); t.renameTo(info(m.id)); main.post { list = (list.filter { it.id != m.id } + m).sortedByDescending { it.made } } }
    private fun show(title: String, detail: String, part: Float? = null) { main.post { if (going) work = Work(title, detail, part) } }
    fun stop() { going = false; wifi?.let { runCatching { it.close() } } }

    private fun job(f: () -> String) {
        if (work != null) { said = "Something is still running."; return }; going = true; work = Work("Starting", "", null)
        thread(name = "maps") { val r = try { f() } catch (_: Stopped) { "Stopped." } catch (e: OutOfMemoryError) { "This area has too much in it. Choose a smaller one." } catch (_: java.net.UnknownHostException) { if (going) "This phone has no internet connection now. Try again later." else "Stopped." } catch (e: Exception) { android.util.Log.w("Hail", "map", e); if (going) (e as? Said)?.message ?: "Could not finish: ${e.message ?: "no connection"}" else "Stopped." }; going = false; main.post { work = null; said = r } }
    }
    private class Said(m: String) : Exception(m)

    // ---------------------------------------------------------------- your own files
    fun addTracks(uris: List<Uri>) = thread { for (u in uris) {
        val n = runCatching { app.contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } }.getOrNull() ?: "tracks.gpx"; val name = n.replace(Regex("[^\\p{L}\\p{N} ._()-]"), "_").takeLast(60)
        val r = try { val b = app.contentResolver.openInputStream(u)!!.use { it.readBytes() }; val c = readTracks(name, b.inputStream()).size; if (c > 0) { File(own, name).writeBytes(b); "Added $name with $c tracks and points." } else "$name has no tracks or points in it." } catch (_: Exception) { "$name could not be read. Use a GPX, KML or KMZ file." }
        main.post { look(); said = r }
    } }
    fun dropTracks(n: String) { File(own, n).delete(); look() }

    // ---------------------------------------------------------------- making a map
    fun make(name: String, box: Area, zoom: Int, layers: Set<Layer>, id: String = "m" + System.currentTimeMillis(), older: Boolean = false) = job {
        val shapes = collect(box, layers); if (!going) throw Stopped(); val m = render(id, name, box, zoom, layers, shapes, older); "${m.name} is ready. Next, send it to your Hail."
    }
    fun renew(m: SavedMap) = make(m.name, m.box, m.zoom, m.layers, m.id, m.onHail)

    fun collect(box: Area, layers: Set<Layer>, live: MapData = MapData("Hail915/${BuildConfig.VERSION_NAME} (https://github.com/woodenworkscanada-cell/Hail-915)") { going }): List<Shape> {
        val to = ArrayList<Shape>(); val seen = HashSet<Long>(); val cells = box.split(.25); val b = Area(box.south - .01, box.west - .01, box.north + .01, box.east + .01); val here = box.touches(ONTARIO); val steps = (if (Layer.BASE in layers) cells.size + 1 else 0) + layers.count { it != Layer.BASE }; var n = 0
        fun step(what: String) = show("Downloading", what, n++.toFloat() / steps)
        if (Layer.BASE in layers) { for ((i, c) in cells.withIndex()) { step("Roads and trails, part ${i + 1} of ${cells.size}"); live.osm(askWays(c), false, seen, to) }; step("Lakes and forests"); live.osm(askAreas(b), false, seen, to) }
        if (Layer.SLED in layers) { step("Snowmobile and ATV routes"); live.osm(askSled(b), true, HashSet(), to) }
        for (l in listOf(Layer.TRAILS, Layer.CROWN, Layer.LEASED, Layer.LOTS)) if (l in layers && here) { step(l.title); for (s in SOURCES[l]!!) live.ontario(s, b, to) }
        if (Layer.MINE in layers) for (f in own.listFiles().orEmpty()) runCatching { to += f.inputStream().use { readTracks(f.name, it) } }
        return to
    }
    fun render(id: String, name: String, box: Area, zoom: Int, layers: Set<Layer>, shapes: List<Shape>, older: Boolean = false): SavedMap {
        show("Drawing", "Sorting ${shapes.size} things"); val index = MapIndex(shapes, box); val all = (FIRST_ZOOM..zoom).flatMap { z -> box.columns(z).flatMap { x -> box.rows(z).map { y -> Triple(z, x, y) } } }
        val file = File(dir, "$id.part"); val next = AtomicInteger(); val done = AtomicInteger(); var bytes = 0L; val pool = Executors.newFixedThreadPool(Runtime.getRuntime().availableProcessors().coerceIn(1, 4))
        try {
            DataOutputStream(BufferedOutputStream(FileOutputStream(file), 1 shl 18)).use { out ->
                val f = (1..4).map { pool.submit(Callable { val d = Drawer(); while (going || !busy()) { val i = next.getAndIncrement(); if (i >= all.size) break; val (z, x, y) = all[i]; val p = pack(d.tile(index, z, x, y)); synchronized(out) { out.writeInt(z); out.writeInt(x); out.writeInt(y); out.writeInt(p.size); out.write(p); bytes += p.size }; val k = done.incrementAndGet(); if (k % 25 == 0) show("Drawing", "$k of ${all.size} tiles", k.toFloat() / all.size) } }) }; f.forEach { try { it.get() } catch (e: ExecutionException) { throw e.cause ?: e } }
            }
            if (done.get() < all.size) throw Stopped(); file.renameTo(data(id)); return SavedMap(id, name, box, zoom, layers, all.size, bytes, System.currentTimeMillis(), older = older).also { save(it) }
        } finally { pool.shutdownNow(); file.delete() }
    }
    private fun busy() = work != null

    // ---------------------------------------------------------------- to the Hail
    private val told = LinkedBlockingQueue<HailWifi>(); private var wifi: Closeable? = null
    fun hailSays(w: HailWifi) { told.offer(w) }
    /** remove: take the map off the Hail and this phone instead. */
    fun send(m: SavedMap, remove: Boolean = false) {
        if (!Hail.connected) { said = "Connect to your Hail first."; return }; if (Hail.info?.cardOk != true) { said = "The Hail has no SD card for maps."; return }; val net = Hail.chosen?.startsWith("tcp:") == true
        if (!net && Build.VERSION.SDK_INT < 29) { said = "Sending maps needs Android 10 or newer."; return }; if (!net && !app.getSystemService(WifiManager::class.java).isWifiEnabled) { said = "Turn on Wi-Fi on this phone, then try again."; return }
        job {
            told.clear(); show("Connecting", "Switching on the Hail's Wi-Fi"); main.post { Hail.mapWifi(false); Hail.mapWifi(true) }
            try {
                val until = System.nanoTime() + 15_000_000_000L; var w: HailWifi? = null
                while (w?.state != 1) { if (!going) throw Stopped(); if (System.nanoTime() > until || w?.state == 2) throw Said("The Hail's Wi-Fi did not start. It needs software 12 or newer."); w = told.poll(500, TimeUnit.MILLISECONDS) ?: w }
                val v = w; if (!remove && v.freeMB < m.tiles * TILE_BYTES.toLong() / 1_000_000 + 5) throw Said("The Hail's card has only ${v.freeMB} MB left. This map needs ${m.tiles * TILE_BYTES.toLong() / 1_000_000} MB.")
                show("Connecting", if (net) "" else "Allow the connection to ${v.name}")
                val at = if (net) null else @SuppressLint("NewApi") HailNetwork(app, v).also { wifi = it }; at?.wait { going }
                var tries = 0; var now = if (remove) m.copy(sent = 0) else m.copy(sent = if (m.done || m.half) 0 else m.sent, half = false); if (remove) save(m.copy(half = true))
                while (true) { val was = now.sent; try { now = carry(now, v, at?.net, if (net) Hail.chosen!!.split(":")[1] else "192.168.4.1", remove); break } catch (e: IOException) { now = progress ?: now; if (!going) throw Stopped(); tries = if (now.sent > was) 0 else tries + 1; if (tries > 4) throw Said(if (remove) "The connection to the Hail was lost. Tap Remove again to finish." else "The connection to the Hail was lost. Send it again and it goes on from here."); show("Connecting", "Lost it for a moment, trying again"); Thread.sleep(1500) } }
                if (remove) { data(m.id).delete(); info(m.id).delete(); main.post { list = list.filter { it.id != m.id } }; "${m.name} is off your Hail and this phone." } else "${m.name} is on your Hail."
            } finally { wifi?.close(); wifi = null; main.post { Hail.mapWifi(false) } }
        }
    }
    @Volatile private var progress: SavedMap? = null
    private fun carry(m: SavedMap, w: HailWifi, net: Network?, host: String, remove: Boolean): SavedMap {
        progress = m; val s = net?.socketFactory?.createSocket() ?: Socket()
        s.use { it.connect(InetSocketAddress(host, w.port), 8000); it.soTimeout = 15000; it.tcpNoDelay = true; val out = DataOutputStream(BufferedOutputStream(it.getOutputStream(), 1 shl 16)); val back = DataInputStream(it.getInputStream()); fun i32(v: Int) = out.writeInt(Integer.reverseBytes(v))
            out.write(w.key.toByteArray()); out.flush(); val hi = ByteArray(6); back.readFully(hi); if (hi[0] != 'H'.code.toByte()) throw Said("That was not a Hail.")
            var sent = m.sent; var waiting = 0; val from = System.nanoTime(); var moved = 0L; fun answer() { when (back.read()) { 1 -> { sent++; waiting-- }; 2 -> throw Said("The Hail could not write to its card. Is it full or worn out?"); else -> throw IOException("damaged") } }
            try { DataInputStream(BufferedInputStream(FileInputStream(data(m.id)), 1 shl 16)).use { f ->
                for (i in 0 until m.tiles) {
                    if (!going) throw Stopped(); val z = f.readInt(); val x = f.readInt(); val y = f.readInt(); val n = f.readInt(); if (i < m.sent) { f.skipBytes(n).let { d -> if (d < n) f.readFully(ByteArray(n - d)) }; continue }; val p = ByteArray(n); f.readFully(p)
                    if (remove && others(m, z, x, y)) { while (waiting > 0) answer(); sent++; continue }       // in order, so that going on after a lost connection leaves nothing behind
                    if (remove) { out.write(2); out.write(z); i32(x); i32(y) } else { out.write(1); out.write(z); i32(x); i32(y); i32(n); i32(crc(p)); out.write(p) }; out.flush(); moved += n; waiting++; while (waiting >= 4 || waiting > 0 && it.getInputStream().available() > 0) answer()
                    if (i % 10 == 0) { val sec = (System.nanoTime() - from) / 1e9; val left = if (sec > 4 && sent > m.sent) ((m.tiles - sent) * sec / (sent - m.sent)).toInt() else -1; show(if (remove) "Removing" else "Sending", "$sent of ${m.tiles} tiles" + if (left > 90) ", about ${(left + 30) / 60} min left" else if (left >= 0) ", under 2 min left" else "", sent.toFloat() / m.tiles); progress = m.copy(sent = sent); if (!remove && i % 100 == 0) save(m.copy(sent = sent)) }
                }
            }; while (waiting > 0) answer(); out.write(3); out.flush(); back.read() } finally { progress = m.copy(sent = sent); if (!remove) save(m.copy(sent = sent)) }
            return m.copy(sent = sent)
        }
    }
    /** Tiles that another map on the Hail also uses stay there. */
    private fun others(m: SavedMap, z: Int, x: Int, y: Int) = list.any { it.id != m.id && it.onHail && z <= it.zoom && x in it.box.columns(z) && y in it.box.rows(z) }
    fun forget(m: SavedMap) { data(m.id).delete(); info(m.id).delete(); list = list.filter { it.id != m.id } }
}

/** Joins the Hail's own Wi-Fi network. Android asks the person first, and other apps keep their connection where the phone can do both. */
@RequiresApi(29) private class HailNetwork(c: Context, w: HailWifi) : ConnectivityManager.NetworkCallback(), Closeable {
    private val m = c.getSystemService(ConnectivityManager::class.java); private val up = CountDownLatch(1); @Volatile var net: Network? = null; @Volatile private var refused = false
    init { m.requestNetwork(NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI).removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET).setNetworkSpecifier(WifiNetworkSpecifier.Builder().setSsid(w.name).setWpa2Passphrase(w.pass).build()).build(), this, 60000) }
    override fun onAvailable(n: Network) { net = n; up.countDown() }
    override fun onUnavailable() { refused = true; up.countDown() }
    fun wait(going: () -> Boolean) { while (!up.await(300, TimeUnit.MILLISECONDS)) if (!going()) throw Stopped(); if (refused) throw IOException("the phone did not join the Hail's Wi-Fi") }
    override fun close() { runCatching { m.unregisterNetworkCallback(this) } }
}
