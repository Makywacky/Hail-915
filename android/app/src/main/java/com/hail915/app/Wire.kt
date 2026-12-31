package com.hail915.app

import java.io.ByteArrayOutputStream

// The bytes between the app and the Hail. The same rules are in firmware/hail915/src/core/phone.cpp.
// Frame: length 2, type 1, contents. Numbers are little-endian, texts are length 1 + UTF-8.

const val NAME_MAX = 16      // bytes, not letters
const val TEXT_MAX = 160

enum class Friendship { NONE, ASKED, ASKS_ME, FRIENDS }
enum class Sent { INCOMING, WAITING, DELIVERED }
data class Place(val lat: Double, val lon: Double)
private val PLACE = Regex("""(?<![\d.\-])(-?\d{1,3}\.\d{3,}), *(-?\d{1,3}\.\d{3,})""")
/** The first place in a text, written like 43.62050, -79.51320. The Hail reads the same. */
fun placeIn(s: String): Place? { val m = PLACE.find(s) ?: return null; val p = Place(m.groupValues[1].toDouble(), m.groupValues[2].toDouble()); return if (p.lat in -85.0..85.0 && p.lon in -180.0..180.0) p else null }
fun meetHere(p: Place) = "Meet here: %.5f, %.5f".format(java.util.Locale.ROOT, p.lat, p.lon)
data class Info(
    val number: Int, val name: String, val battery: Int, val charging: Boolean, val radioOk: Boolean, val cardOk: Boolean, val visible: Boolean,
    val clash: Boolean, val satellites: Int, val place: Place?, val version: String,
    val relay: Int = 1,       // for others: 0 nothing, 1 pass on, 2 pass on and never sleep
)
data class Contact(
    val number: Int, val state: Friendship, val unread: Int, val live: Boolean, val sharing: Boolean, val asleep: Boolean, val calling: Boolean,
    val heardAgo: Long?, val rssi: Int, val place: Place?, val placeAgo: Long, val kmh: Int, val battery: Int, val shareMinutes: Long, val name: String,
    val hops: Int = 0,        // how many other Hails are in between, 3 = three or more
) { val title get() = name.ifEmpty { pretty(number) } }
data class Wired(val number: Int, val seq: Int, val state: Sent, val epoch: Long, val old: Boolean, val text: String)
data class Near(val number: Int, val rssi: Int, val ago: Long, val name: String)

sealed interface FromHail
data class InfoFrame(val info: Info) : FromHail
data class ContactsFrame(val list: List<Contact>) : FromHail
data class MessageFrame(val m: Wired) : FromHail
data class NearbyFrame(val list: List<Near>) : FromHail
data class AnswerFrame(val command: Int, val ok: Boolean) : FromHail
data object Synced : FromHail
/** The Hail goes to standby and disconnects in this many seconds. 0: not any more. */
data class StandbyFrame(val seconds: Int) : FromHail
data class WifiFrame(val w: HailWifi) : FromHail

fun pretty(n: Int): String = if (n < 1000000) "Same number as another friend" else "%03d-%04d".format(n / 10000, n % 10000)      // the Hail files a second friend with one number under a small one
fun parseNumber(s: String): Int? = s.filter { it.isDigit() }.takeIf { it.length == 7 }?.toInt()?.takeIf { it >= 1000000 }
fun bytesOf(s: String) = s.toByteArray(Charsets.UTF_8).size
/** Shortens to at most max bytes without cutting a letter in half. */
fun fit(s: String, max: Int): String { var t = s; while (bytesOf(t) > max) t = t.substring(0, t.offsetByCodePoints(t.length, -1)); return t }

/** The way the Hail stores a text: line ends become spaces. */
fun plain(s: String) = String(CharArray(s.length) { if (s[it] < ' ') ' ' else s[it] })
/** The first letter for a round picture. An emoji is two characters long and stays whole. */
fun initial(s: String): String = if (s.isEmpty()) "?" else s.substring(0, s.offsetByCodePoints(0, 1)).uppercase()

class BadFrame : Exception()

private class Reader(val b: ByteArray, var at: Int) {
    fun u8(): Int { if (at >= b.size) throw BadFrame(); return b[at++].toInt() and 255 }
    fun u16() = u8() or (u8() shl 8)
    fun i32() = u16() or (u16() shl 16)
    fun u32() = i32().toLong() and 0xFFFFFFFFL
    fun str(): String { val n = u8(); if (at + n > b.size) throw BadFrame(); return String(b, at, n, Charsets.UTF_8).also { at += n } }
    fun place(): Place { val la = i32(); val lo = i32(); return Place(la / 1e7, lo / 1e7) }
}

/** Turns the contents of one frame (type first) into something the app understands. Unknown types give null, so a newer Hail still works. */
fun decode(f: ByteArray): FromHail? {
    val r = Reader(f, 1)
    return when (f.firstOrNull()?.toInt()) {
        1 -> {
            r.u8(); val number = r.i32(); val name = r.str(); val battery = r.u8(); val x = r.u8(); val sats = r.u8(); val place = r.place(); val version = r.str()
            InfoFrame(Info(number, name, battery, x and 1 != 0, x and 4 != 0, x and 8 != 0, x and 16 != 0, x and 32 != 0, sats, place.takeIf { x and 2 != 0 }, version, x shr 6))
        }
        2 -> ContactsFrame(List(r.u8()) {
            val number = r.i32(); val state = Friendship.entries.getOrNull(r.u8()) ?: throw BadFrame(); val unread = r.u8(); val x = r.u8(); val heard = r.u32(); val rssi = -r.u8()
            val place = r.place(); val kmh = r.u8(); val battery = r.u8(); val placeAgo = r.u32(); val minutes = r.u32(); val name = r.str()
            Contact(number, state, unread, x and 2 != 0, x and 4 != 0, x and 8 != 0, x and 16 != 0, heard.takeIf { x and 1 != 0 }, rssi, place.takeIf { x and 32 != 0 }, placeAgo, kmh, battery, minutes, name, x shr 6)
        })
        3 -> { val number = r.i32(); val seq = r.u16(); val state = Sent.entries.getOrNull(r.u8()) ?: throw BadFrame(); val epoch = r.u32(); val old = r.u8() != 0; MessageFrame(Wired(number, seq, state, epoch, old, r.str())) }
        4 -> NearbyFrame(List(r.u8()) { val n = r.i32(); val rssi = -r.u8(); val ago = r.u32(); Near(n, rssi, ago, r.str()) })
        5 -> AnswerFrame(r.u8(), r.u8() != 0)
        6 -> Synced
        7 -> StandbyFrame(r.u8())
        8 -> { val s = r.u8(); val port = r.u16(); val key = r.str(); val name = r.str(); val pass = r.str(); WifiFrame(HailWifi(s, port, key, r.u32(), name, pass)) }
        else -> null
    }
}

/** Collects pieces of any size and gives back whole frames, without their length. */
class Frames {
    private val buffer = ByteArrayOutputStream()
    fun reset() = buffer.reset()
    fun add(piece: ByteArray): List<ByteArray> {
        buffer.write(piece); val b = buffer.toByteArray(); val out = ArrayList<ByteArray>(); var at = 0
        while (b.size - at >= 2) {
            val n = (b[at].toInt() and 255) or ((b[at + 1].toInt() and 255) shl 8); if (n == 0 || n > 4000) throw BadFrame()
            if (b.size - at < n + 2) break
            out += b.copyOfRange(at + 2, at + 2 + n); at += n + 2
        }
        buffer.reset(); buffer.write(b, at, b.size - at); return out
    }
}

/** Orders to the Hail. */
object Say {
    const val TEXT = 7; const val ADD = 3; const val SHARE = 8
    private fun frame(type: Int, fill: ByteArrayOutputStream.() -> Unit = {}): ByteArray {
        val body = ByteArrayOutputStream().apply { write(type); fill() }.toByteArray(); return byteArrayOf(body.size.toByte(), (body.size shr 8).toByte()) + body
    }
    private fun ByteArrayOutputStream.i32(v: Int) { for (i in 0..3) write(v ushr 8 * i) }
    private fun ByteArrayOutputStream.str(s: String, max: Int) { val b = fit(s, max).toByteArray(Charsets.UTF_8); write(b.size); write(b, 0, b.size) }
    fun hello() = frame(1) { write(1) }
    fun name(s: String) = frame(2) { str(s, NAME_MAX) }
    fun add(n: Int, name: String) = frame(ADD) { i32(n); str(name, NAME_MAX) }
    fun accept(n: Int) = frame(4) { i32(n) }
    fun remove(n: Int) = frame(5) { i32(n) }
    fun rename(n: Int, name: String) = frame(6) { i32(n); str(name, NAME_MAX) }
    fun text(n: Int, s: String) = frame(TEXT) { i32(n); str(s, TEXT_MAX) }
    fun share(n: Int, seconds: Int) = frame(SHARE) { i32(n); i32(seconds) }
    fun stop(n: Int) = frame(9) { i32(n) }
    fun read(n: Int) = frame(10) { i32(n) }
    fun look() = frame(11)
    fun visible(v: Boolean) = frame(12) { write(if (v) 1 else 0) }
    fun time(epoch: Long) = frame(13) { i32(epoch.toInt()) }
    fun relay(v: Int) = frame(16) { write(v) }
    fun mapWifi(on: Boolean) = frame(17) { write(if (on) 1 else 0) }
    fun stay() = frame(15)
    fun place(p: Place, kmh: Int) = frame(14) { i32(Math.round(p.lat * 1e7).toInt()); i32(Math.round(p.lon * 1e7).toInt()); write(kmh.coerceIn(0, 255)) }
}
