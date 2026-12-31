package com.hail915.app

import android.Manifest
import android.app.*
import android.bluetooth.BluetoothAdapter
import android.content.*
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.os.Build
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import androidx.core.app.Person
import androidx.core.app.RemoteInput
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat

/** Keeps the connection while the app is not on screen, and tells you about new texts. */
class LinkService : Service() {
    private val bluetooth = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) { when (i.getIntExtra(BluetoothAdapter.EXTRA_STATE, 0)) { BluetoothAdapter.STATE_ON -> Hail.bluetoothChanged(true); BluetoothAdapter.STATE_TURNING_OFF -> Hail.bluetoothChanged(false) } }
    }
    override fun onBind(i: Intent?) = null
    override fun onCreate() {
        super.onCreate(); channels(this)
        ContextCompat.registerReceiver(this, bluetooth, IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED), ContextCompat.RECEIVER_EXPORTED)
        Hail.arrived = { c, m -> tell(this, c, m) }; Hail.asked = { c -> if (!Hail.visible) asks(this, c) }
        Hail.changed = { if (allowed(this)) getSystemService(NotificationManager::class.java).notify(1, running()) }
    }
    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        try { ServiceCompat.startForeground(this, 1, running(), if (Build.VERSION.SDK_INT >= 29) ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE else 0) } catch (_: Exception) { stopSelf(); return START_NOT_STICKY }
        if (Hail.chosen == null) { stopSelf(); return START_NOT_STICKY }
        Hail.connect(); return START_STICKY
    }
    override fun onDestroy() { runCatching { unregisterReceiver(bluetooth) }; Hail.changed = {}; super.onDestroy() }
    private fun running() = NotificationCompat.Builder(this, "link").setSmallIcon(R.drawable.ic_note).setOngoing(true).setSilent(true).setShowWhen(false)
        .setContentTitle(when { Hail.standbyAt != 0L -> "Your Hail will disconnect soon"; Hail.connected -> "Hail connected"; Hail.asleep -> "Your Hail is in standby"; Hail.status == Status.PAIRING -> "Pairing"; else -> "Looking for your Hail" })
        .apply {
            if (Hail.standbyAt != 0L) setContentText("It is going to standby. Unsent text is saved.").addAction(R.drawable.ic_note, "Stay connected", PendingIntent.getBroadcast(this@LinkService, 0, Intent(this@LinkService, ReplyReceiver::class.java).putExtra("stay", true), PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE))
            else if (Hail.asleep) setContentText("Press its power button to reconnect. A text from a friend wakes it too.")
        }.setContentIntent(open(this, 0)).build()

    companion object {
        fun allowed(c: Context) = Build.VERSION.SDK_INT < 33 || ContextCompat.checkSelfPermission(c, Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED
        fun start(c: Context) { runCatching { ContextCompat.startForegroundService(c, Intent(c, LinkService::class.java)) } }
        fun channels(c: Context) = c.getSystemService(NotificationManager::class.java).run {
            createNotificationChannel(NotificationChannel("text", "Texts", NotificationManager.IMPORTANCE_HIGH)); createNotificationChannel(NotificationChannel("link", "Connection to the Hail", NotificationManager.IMPORTANCE_LOW))
        }
        const val FRIENDS_PAGE = -1
        fun open(c: Context, n: Int): PendingIntent = PendingIntent.getActivity(c, n, Intent(c, MainActivity::class.java).putExtra("chat", n).setFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP), PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
        fun clear(c: Context, n: Int) = NotificationManagerCompat.from(c).cancel(n)
        /** Someone new wants to be friends. The Friends page has the buttons. */
        fun asks(c: Context, who: Contact) {
            if (!allowed(c)) return
            val n = NotificationCompat.Builder(c, "text").setSmallIcon(R.drawable.ic_note).setColor(0xFFFF8348.toInt()).setAutoCancel(true).setCategory(NotificationCompat.CATEGORY_SOCIAL).setPriority(NotificationCompat.PRIORITY_HIGH)
                .setContentTitle("${who.title} wants to be friends").setContentText("Tap to accept or decline").setContentIntent(open(c, FRIENDS_PAGE)).build()
            try { NotificationManagerCompat.from(c).notify(who.number, n) } catch (_: SecurityException) {}
        }
        /** One notification per friend, with their unread texts and a box to answer. */
        fun tell(c: Context, who: Contact?, m: Wired) {
            if (!allowed(c)) return; val name = who?.title ?: pretty(m.number); val them = Person.Builder().setName(name).build()
            val style = NotificationCompat.MessagingStyle(Person.Builder().setName("You").build())
            val unread = Hail.store.chat(Hail.me, m.number, 20).takeLastWhile { it.state == Sent.INCOMING }.takeLast(maxOf(1, (who?.unread ?: 0)).coerceAtMost(6)); for (t in unread) style.addMessage(t.text, t.at, them)
            val box = RemoteInput.Builder("answer").setLabel("Reply over radio").build()
            val answer = PendingIntent.getBroadcast(c, m.number, Intent(c, ReplyReceiver::class.java).putExtra("to", m.number), PendingIntent.FLAG_UPDATE_CURRENT or (if (Build.VERSION.SDK_INT >= 31) PendingIntent.FLAG_MUTABLE else 0))
            val n = NotificationCompat.Builder(c, "text").setSmallIcon(R.drawable.ic_note).setColor(0xFFFF8348.toInt()).setStyle(style).setAutoCancel(true).setCategory(NotificationCompat.CATEGORY_MESSAGE).setPriority(NotificationCompat.PRIORITY_HIGH)
                .setContentIntent(open(c, m.number)).addAction(NotificationCompat.Action.Builder(R.drawable.ic_note, "Reply", answer).addRemoteInput(box).setAllowGeneratedReplies(false).build()).build()
            try { NotificationManagerCompat.from(c).notify(m.number, n) } catch (_: SecurityException) {}
        }
    }
}

class ReplyReceiver : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        if (i.getBooleanExtra("stay", false)) { Hail.stay(); return }
        val to = i.getIntExtra("to", 0); val s = RemoteInput.getResultsFromIntent(i)?.getCharSequence("answer")?.toString()?.trim().orEmpty(); if (to == 0 || s.isEmpty()) return
        val why = when { bytesOf(s) > TEXT_MAX -> "Not sent: at most $TEXT_MAX letters"; Hail.text(to, s) -> null; else -> "Not sent: your Hail is not connected" }
        if (why == null) { Hail.read(to); LinkService.clear(c, to) }
        else { if (s !in Hail.draft(to)) Hail.putBack(to, s); if (LinkService.allowed(c)) try { NotificationManagerCompat.from(c).notify(to, NotificationCompat.Builder(c, "text").setSmallIcon(R.drawable.ic_note).setContentTitle(why).setContentText("It waits in the chat: $s").setStyle(NotificationCompat.BigTextStyle().bigText("It waits in the chat: $s")).setAutoCancel(true).setContentIntent(LinkService.open(c, to)).build()) } catch (_: SecurityException) {} }
    }
}

/** After the phone restarts, or the app is updated, the connection comes back without opening the app. */
class StartReceiver : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) { if (Hail.chosen != null && (i.action == Intent.ACTION_BOOT_COMPLETED || i.action == Intent.ACTION_MY_PACKAGE_REPLACED)) LinkService.start(c) }
}
