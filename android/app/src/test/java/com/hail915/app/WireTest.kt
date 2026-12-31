package com.hail915.app

import org.junit.Assert.*
import org.junit.Test

class WireTest {
    // these bytes came out of the Hail's own code (firmware/test/fake_hail.cpp)
    private val info = byteArrayOf(1, 1, 0xaa.toByte(), 0xca.toByte(), 0x5a, 0, 3, 'M'.code.toByte(), 'a'.code.toByte(), 'x'.code.toByte(), 82, 0x1e, 9) + byteArrayOf(0xc8.toByte(), 0xf5.toByte(), 0xff.toByte(), 0x19, 0xa0.toByte(), 0x3f, 0x9b.toByte(), 0xd0.toByte()) + byteArrayOf(4) + "test".toByteArray()
    @Test fun readsInfo() { val i = (decode(info) as InfoFrame).info; assertEquals(5950122, i.number); assertEquals("Max", i.name); assertEquals(82, i.battery); assertEquals(43.62, i.place!!.lat, .01); assertEquals(-79.51, i.place!!.lon, .01); assertTrue(i.radioOk && i.visible && !i.charging); assertEquals(0, i.relay); assertEquals(2, (decode(info.clone().also { it[11] = 0x9e.toByte() }) as InfoFrame).info.relay) }
    @Test fun piecesOfAnySize() { val f = Say.text(5950122, "Zoë"); for (size in 1..f.size) { val g = Frames(); val out = (f + f).toList().chunked(size).flatMap { g.add(it.toByteArray()) }; assertEquals(2, out.size); assertArrayEquals(f.copyOfRange(2, f.size), out[1]) } }
    @Test fun cutFramesAreRefused() { for (n in 1 until info.size) assertThrows(BadFrame::class.java) { decode(info.copyOf(n)) } }
    @Test fun standby() { assertEquals(StandbyFrame(30), decode(byteArrayOf(7, 30))); assertArrayEquals(byteArrayOf(1, 0, 15), Say.stay()) }
    @Test fun unknownIsIgnored() = assertNull(decode(byteArrayOf(99, 1, 2)))
    @Test fun fitting() { assertEquals("a".repeat(15), fit("a".repeat(15) + "ë", 16)); assertEquals("👍", fit("👍👍", 7)) }
    @Test fun numbers() { assertEquals("595-0122", pretty(5950122)); assertEquals(5950122, parseNumber("595-0122")); assertNull(parseNumber("595012")); assertNull(parseNumber("001-2345")); assertEquals("Same number as another friend", pretty(12345)) }
    @Test fun places() { val p = Place(43.6205, -79.5132); assertEquals("Meet here: 43.62050, -79.51320", meetHere(p)); assertEquals(p, placeIn(meetHere(p))); assertEquals(p, placeIn("at 43.62050,-79.51320!")); for (s in listOf("", "at 5.30, 6.15", "99.12345, 10.12345", "1.2.34567, 8.1234", "43.62050")) assertNull(s, placeIn(s)) }
    @Test fun letters() { assertEquals("Z", initial("zoë")); assertEquals("👍", initial("👍 Bob")); assertEquals("?", initial("")); assertEquals("a b", plain("a\nb")) }
}
