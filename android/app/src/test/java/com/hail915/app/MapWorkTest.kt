package com.hail915.app

import org.junit.Assert.*
import org.junit.Test
import kotlin.math.abs
import kotlin.random.Random

class MapWorkTest {
    private fun unpack(p: ByteArray): ByteArray { val o = java.io.ByteArrayOutputStream(); var i = 0; while (i < p.size) { val c = p[i++].toInt() and 255; if (c < 128) { o.write(p, i, c + 1); i += c + 1 } else { val n = ((c and 127) shl 8 or (p[i].toInt() and 255)) + 4; repeat(n) { o.write(p[i + 1].toInt()) }; i += 2 } }; return o.toByteArray() }
    @Test fun packing() { val r = Random(5); for (a in listOf(ByteArray(66048), ByteArray(66048) { r.nextInt().toByte() }, ByteArray(66048) { (it / 700).toByte() }, ByteArray(66048) { if (r.nextInt(30) == 0) 9 else 3 }, byteArrayOf(1, 1, 1), byteArrayOf(1, 1, 1, 1, 2), ByteArray(0))) assertArrayEquals(a, unpack(pack(a))); assertTrue(pack(ByteArray(66048)).size < 12) }
    @Test fun colours() {
        fun back(t: ByteArray, i: Int): Int { val k = (t[512 + i].toInt() and 255) * 2; return (t[k].toInt() and 255) or (t[k + 1].toInt() and 255 shl 8) }
        fun c565(p: Int) = (p ushr 19 and 31 shl 11) or (p ushr 10 and 63 shl 5) or (p ushr 3 and 31)
        val few = IntArray(65536) { intArrayOf(0xEFECE4, 0x9CC8E6, 0xBBD6A5)[it % 3] }; val a = reduce(few); assertEquals(TILE_BYTES, a.size); for (i in 0..9) assertEquals(c565(few[i]), back(a, i))
        val many = IntArray(65536) { if (it % 2 == 0) 0xEFECE4 else (it shr 8) shl 16 or ((it and 255) shl 8) or 0x40 }; val b = reduce(many); assertEquals(c565(0xEFECE4), back(b, 0)); var worst = 0; for (i in 1..65535 step 2) { val x = c565(many[i]); val y = back(b, i); worst = maxOf(worst, abs((x ushr 11) - (y ushr 11)), abs((x ushr 5 and 63) - (y ushr 5 and 63)) / 2) }; assertTrue("$worst", worst <= 6)
    }
    @Test fun places() {
        assertEquals(1 shl 29, worldX(0.0)); assertEquals(1 shl 29, worldY(0.0)); val b = Area(43.6532, -79.3832, 43.6532, -79.3832); assertEquals(4579..4579, b.columns(14)); assertEquals(5979..5979, b.rows(14))
        val a = Area(44.0, -79.0, 44.5, -78.0); assertEquals(8, a.split(.25).size); assertTrue(abs(a.km2 - 4440) < 60); assertTrue(a.touches(ONTARIO)); assertFalse(Area(49.0, -123.0, 49.5, -122.0).touches(ONTARIO))
    }
    @Test fun outlines() {
        val r = rings(listOf(intArrayOf(0, 0, 10, 0), intArrayOf(10, 10, 10, 0), intArrayOf(10, 10, 0, 10, 0, 0), intArrayOf(5, 5, 6, 5, 6, 6, 5, 5))); assertEquals(2, r.size); assertEquals(setOf(8, 14), r.map { it.size }.toSet())
        val c = clip(intArrayOf(-100, -100, 100, -100, 100, 100, -100, 100), 0, 0, 50, 50); assertTrue(c.size >= 8); for (i in c) assertTrue(i in 0..50); assertEquals(0, clip(intArrayOf(200, 200, 300, 200, 300, 300), 0, 0, 50, 50).size)
    }
    @Test fun files() {
        val gpx = """<?xml version="1.0"?><gpx><wpt lat="44.1" lon="-79.1"><name>Stand &amp; cabin</name></wpt><trk><name>Loop</name><trkseg><trkpt lat="44" lon="-79"/><trkpt lat="44.01" lon="-79.01"><ele>3</ele></trkpt></trkseg><trkseg><trkpt lat="45" lon="-79"/><trkpt lat="45.01" lon="-79.01"/></trkseg></trk></gpx>"""
        val g = readTracks("a.gpx", gpx.byteInputStream()); assertEquals(listOf("mark", "mine"), g.map { it.kind }); assertEquals("Stand & cabin", g[0].name); assertEquals(2, g[1].lines.size); assertEquals(worldX(-79.0), g[1].lines[0][0])
        val kml = """<kml xmlns="http://www.opengis.net/kml/2.2"><Document><name>File</name><Placemark><name>Road</name><LineString><coordinates>-79,44,0 -79.1,44.1,0
            -79.2,44.2,0</coordinates></LineString></Placemark><Placemark><name>Camp</name><Point><coordinates>-79,44</coordinates></Point></Placemark></Document></kml>"""
        val k = readTracks("b.KML", kml.byteInputStream()); assertEquals(listOf("mine" to "Road", "mark" to "Camp"), k.map { it.kind to it.name }); assertEquals(6, k[0].lines[0].size)
        val z = java.io.ByteArrayOutputStream(); java.util.zip.ZipOutputStream(z).use { it.putNextEntry(java.util.zip.ZipEntry("doc.kml")); it.write(kml.toByteArray()) }; assertEquals(2, readTracks("c.kmz", z.toByteArray().inputStream()).size)
    }
    @Test fun wifiFrame() { val f = byteArrayOf(8, 1, 0xBF.toByte(), 0x23, 2, 'k'.code.toByte(), 'y'.code.toByte(), 1, 'N'.code.toByte(), 1, 'P'.code.toByte(), 0x10, 0x27, 0, 0); assertEquals(HailWifi(1, 9151, "ky", 10000, "N", "P"), (decode(f) as WifiFrame).w) }
}
