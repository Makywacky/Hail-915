package com.hail915.app

import android.app.Application
import android.content.Context
import android.content.Intent
import android.os.Handler
import android.os.Looper
import android.util.Base64
import androidx.compose.runtime.getValue
import android.os.SystemClock
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat

class App : Application() { override fun onCreate() { super.onCreate(); Hail.begin(this); Maps.begin(this) } }

enum class Status { NONE, WAITING, CONNECTING, PAIRING, CONNECTED }

/** The one Hail this phone works with. The screens read it, the service keeps it alive. Main thread only. */
object Hail : LinkEvents {
    lateinit var app: Context private set
    lateinit var store: Store private set
    private val prefs by lazy { app.getSharedPreferences("hail", Context.MODE_PRIVATE) }
    private val main = Handler(Looper.getMainLooper()); private val frames = Frames(); private var link: Link? = null; private var first = false; private var tries = 0

    var status by mutableStateOf(Status.NONE); private set
    var info by mutableStateOf<Info?>(null); private set
    var contacts by mutableStateOf<List<Contact>>(emptyList()); private set
    var nearby by mutableStateOf<List<Near>>(emptyList()); private set
    var texts by mutableIntStateOf(0); private set                       // goes up when a text came in or changed
    var problem by mutableStateOf<String?>(null)
    var chosen by mutableStateOf<String?>(null); private set
    var visible = false                                                  // the app is on screen
    var pin by mutableStateOf<Place?>(null)                              // a place marked on the map
    var openChat: Int? = null                                            // on screen now, so no notification
    var arrived: (Contact?, Wired) -> Unit = { _, _ -> }
    var asked: (Contact) -> Unit = {}                                    // someone new wants to be friends
    var changed: () -> Unit = {}
    private var contactsAt = 0L
    var standbyAt by mutableLongStateOf(0L); private set                 // when the Hail will disconnect for standby (elapsedRealtime), 0 = not soon
    var asleep by mutableStateOf(false); private set                     // it told us before it went
    private val drafts = mutableStateMapOf<String, String>(); private val draftFile by lazy { app.getSharedPreferences("drafts", Context.MODE_PRIVATE) }
    private val unanswered = ArrayDeque<Pair<Int, String>>(); private var stayedAt = 0L; private val returned = ArrayList<Pair<Int, String>>()

    // Half-typed texts are kept at every letter, so nothing is lost when the Hail, the app or the phone stops.
    fun draft(n: Int) = drafts["$me/$n"] ?: ""
    fun draft(n: Int, s: String) { val k = "$me/$n"; if (s.isEmpty()) drafts.remove(k) else drafts[k] = s; draftFile.edit().run { if (s.isEmpty()) remove(k) else putString(k, s) }.apply() }
    fun putBack(n: Int, s: String) { val d = draft(n); draft(n, if (d.isBlank()) s else "$s\n$d") }

    fun begin(c: Context) {
        app = c.applicationContext; store = Store(app); chosen = prefs.getString("address", null)
        // what the Hail last said, so the app has something to show before it connects
        for (k in listOf("info", "contacts")) prefs.getString(k, null)?.let { s -> runCatching { take(decode(Base64.decode(s, 0)), true) } }
        for ((k, v) in draftFile.all) if (v is String) drafts[k] = v
        if (chosen != null) status = Status.WAITING
    }
    fun find(n: Int) = contacts.firstOrNull { it.number == n }
    val me get() = info?.number ?: 0
    val connected get() = status == Status.CONNECTED

    fun choose(address: String) { drop(); if (address != chosen) { info = null; contacts = emptyList(); prefs.edit().clear().putString("address", address).apply() }; chosen = address; first = true; tries = 0; returned.clear(); problem = null; LinkService.start(app); connect() }
    fun forget() { drop(); chosen = null; info = null; contacts = emptyList(); nearby = emptyList(); status = Status.NONE; problem = null; prefs.edit().clear().apply(); app.stopService(Intent(app, LinkService::class.java)); changed() }
    private fun drop() { standbyAt = 0; asleep = false; giveBack(); main.removeCallbacksAndMessages(null); link?.close(); link = null }
    fun connect() {
        val a = chosen ?: return; if (link != null) return; frames.reset(); status = if (first) Status.CONNECTING else Status.WAITING
        if (BuildConfig.DEBUG && a.startsWith("tcp:")) { val (_, host, port) = a.split(":"); link = NetLink(host, port.toInt(), this); return }
        val b = adapter(app); if (b?.isEnabled != true) { lost(Lost.BLUETOOTH_OFF); return }
        try { link = BleLink(app, b.getRemoteDevice(a), !first, this) } catch (_: SecurityException) { lost(Lost.NO_PERMISSION) }
        changed()
    }
    fun bluetoothChanged(on: Boolean) { if (chosen == null || chosen!!.startsWith("tcp:")) return; if (on) { if (link == null) { main.removeCallbacksAndMessages(null); connect() } } else { link?.close(); link = null; lost(Lost.BLUETOOTH_OFF) } }

    /** Texts that the Hail never confirmed go back into the box. */
    private fun giveBack() { if (unanswered.isEmpty()) return; for ((n, s) in unanswered.reversed()) putBack(n, s); returned += unanswered; unanswered.clear(); problem = "The Hail disconnected before your text was sent. It is back in the text box." }

    /** The Hail did take that text and only its answer got lost: out of the box again, so that nobody sends it twice. */
    private fun takenAfterAll(m: Wired) { val r = returned.firstOrNull { it.first == m.number && plain(it.second) == m.text } ?: return; returned -= r; val d = draft(r.first); if (d == r.second || d.startsWith(r.second + "\n")) draft(r.first, d.removePrefix(r.second).removePrefix("\n")) }

    // ---- from the link
    override fun pairing() { status = Status.PAIRING; problem = null; changed() }
    override fun ready() {
        frames.reset(); store.newConnection(); tries = 0; link?.send(Say.hello()); link?.send(Say.time(System.currentTimeMillis() / 1000)); first = false; problem = null
    }
    override fun lost(why: Lost) {
        link = null; val again = first; val was = status; nearby = emptyList(); status = Status.WAITING; giveBack()
        if (standbyAt != 0L) { asleep = SystemClock.elapsedRealtime() > standbyAt - 3000; standbyAt = 0 }
        when (why) {
            Lost.NOT_PAIRED -> { first = false; problem = "Pairing did not work. Type the code that the Hail shows. If it still fails, remove the Hail in your phone's Bluetooth settings and try again."; if (was == Status.PAIRING || again) { changed(); return } }
            Lost.NO_PERMISSION -> { problem = "Allow \"Nearby devices\" for this app in your phone's settings."; changed(); return }
            Lost.BLUETOOTH_OFF -> { problem = "Bluetooth is off."; changed(); return }
            Lost.GONE -> if (again && ++tries >= 3) { first = false; problem = "Can't reach the Hail. Is it on and close by?" }
        }
        main.postDelayed({ connect() }, if (again) 500 else 1500); changed()
    }
    override fun bytes(b: ByteArray) {
        try { for (f in frames.add(b)) { val d = try { decode(f) } catch (_: BadFrame) { null }; take(d, false); if (d is InfoFrame) keep("info", f); if (d is ContactsFrame && System.currentTimeMillis() - contactsAt > 5000) { contactsAt = System.currentTimeMillis(); keep("contacts", f) } } }
        catch (_: BadFrame) { link?.close(); lost(Lost.GONE) }
    }
    private fun keep(k: String, f: ByteArray) = prefs.edit().putString(k, Base64.encodeToString(f, Base64.NO_WRAP)).apply()
    private fun take(d: FromHail?, old: Boolean) {
        when (d) {
            is InfoFrame -> { info = d.info; if (!old && status != Status.CONNECTED) { asleep = false; status = Status.CONNECTED; changed() } }
            is ContactsFrame -> { val had = contacts; contacts = d.list; if (!old) for (c in d.list) { val before = had.firstOrNull { it.number == c.number }?.state; if (c.state == Friendship.ASKS_ME && before != c.state) asked(c) else if (c.state != Friendship.ASKS_ME && before == Friendship.ASKS_ME) LinkService.clear(app, c.number) }; openChat?.let { read(it) } }
            is NearbyFrame -> nearby = d.list
            is MessageFrame -> if (me != 0) {
                val new = store.put(me, d.m, System.currentTimeMillis()); texts++; val c = find(d.m.number); if (new && d.m.state != Sent.INCOMING) takenAfterAll(d.m)
                if (new && d.m.state == Sent.INCOMING && d.m.number != openChat && (!d.m.old || (c?.unread ?: 0) > 0)) arrived(c, d.m)
            }
            is WifiFrame -> Maps.hailSays(d.w)
            is StandbyFrame -> { standbyAt = if (d.seconds == 0) 0 else SystemClock.elapsedRealtime() + d.seconds * 1000L; changed() }
            is AnswerFrame -> { if (d.command == Say.TEXT) unanswered.removeFirstOrNull()?.let { (n, s) -> if (!d.ok) putBack(n, s) }; if (!d.ok) problem = when (d.command) { Say.TEXT -> "The Hail could not send that. You can only text friends who accepted."; Say.ADD -> "That number can't be added."; Say.SHARE -> "You can share your location with 8 friends at most."; else -> null } }
            Synced, null -> {}
        }
    }
    // ---- to the Hail
    private fun say(b: ByteArray): Boolean { if (!connected) { problem = "Your Hail is not connected."; return false }; link?.send(b); return true }
    fun name(s: String) = say(Say.name(s)); fun add(n: Int, name: String) = say(Say.add(n, name)); fun accept(n: Int) = say(Say.accept(n)); fun rename(n: Int, s: String) = say(Say.rename(n, s))
    fun remove(n: Int): Boolean = say(Say.remove(n)).also { if (it) { store.forget(me, n); draft(n, ""); texts++ } }
    fun text(n: Int, s: String) = say(Say.text(n, s)).also { if (it) unanswered += n to s }
    fun mapWifi(on: Boolean) { if (connected) link?.send(Say.mapWifi(on)) }
    fun stay() { if (connected) { stayedAt = SystemClock.elapsedRealtime(); link?.send(Say.stay()) } }
    fun typing() { if (standbyAt != 0L || SystemClock.elapsedRealtime() - stayedAt > 20000) stay() }      // typing counts as using the Hail
    fun share(n: Int, seconds: Int) = say(Say.share(n, seconds)); fun stop(n: Int) = say(Say.stop(n)); fun look() = say(Say.look()); fun visible(v: Boolean) = say(Say.visible(v)); fun relay(v: Int) = say(Say.relay(v))
    fun read(n: Int) { if (connected && (find(n)?.unread ?: 0) > 0) link?.send(Say.read(n)) }
    fun lend(p: Place, kmh: Int) { if (connected) link?.send(Say.place(p, kmh)) }
    var lending: Boolean get() = prefs.getBoolean("lend", false); set(v) { prefs.edit().putBoolean("lend", v).apply() }
}
