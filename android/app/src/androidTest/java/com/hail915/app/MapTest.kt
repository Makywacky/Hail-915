package com.hail915.app

import android.graphics.Bitmap
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Drawing with small answers written by hand, and one look at the real servers that may fail without failing the build. */
@RunWith(AndroidJUnit4::class)
class MapTest {
    private val c = InstrumentationRegistry.getInstrumentation().targetContext; private val d = MapData("Hail915/test (https://github.com/woodenworkscanada-cell/Hail-915)") { true }
    private fun picture(name: String, shapes: List<Shape>, box: Area, z: Int) { val i = MapIndex(shapes, box); val g = Drawer(); val xs = box.columns(z).toList().let { it.drop((it.size - 3) / 2).take(3) }; val ys = box.rows(z).toList().let { it.drop((it.size - 3) / 2).take(3) }; val b = Bitmap.createBitmap(256 * xs.size, 256 * ys.size, Bitmap.Config.ARGB_8888); val k = android.graphics.Canvas(b); for ((m, x) in xs.withIndex()) for ((n, y) in ys.withIndex()) k.drawBitmap(g.draw(i, z, x, y), m * 256f, n * 256f, null); File(c.getExternalFilesDir(null), "map-$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } }
    @Test fun readsAndDraws() {
        val osm = """{"version":0.6,"elements":[{"type":"way","id":1,"geometry":[{"lat":44.0,"lon":-79.02},{"lat":44.0,"lon":-78.98}],"tags":{"highway":"secondary","name":"Test Road"}},{"type":"way","id":2,"geometry":[null,{"lat":43.99,"lon":-79.0},{"lat":44.01,"lon":-79.0}],"tags":{"highway":"track"}},
            {"type":"node","id":3,"lat":44.004,"lon":-79.004,"tags":{"place":"village","name":"Testville"}},{"type":"relation","id":4,"members":[{"type":"way","ref":9,"role":"outer","geometry":[{"lat":44.001,"lon":-79.01},{"lat":44.006,"lon":-79.01},{"lat":44.006,"lon":-79.005}]},{"type":"way","ref":8,"role":"outer","geometry":[{"lat":44.001,"lon":-79.01},{"lat":44.006,"lon":-79.005}]}],"tags":{"natural":"water","name":"Test Lake"}}]}"""
        val s = ArrayList<Pair<Long, Shape>>(); d.readOsm(osm.byteInputStream(), false, s); assertEquals(listOf("secondary", "track", "village", "water"), s.map { it.second.kind }); assertEquals(1, s[3].second.lines.size)
        val e = ArrayList<Shape>(); assertFalse(d.readEsri("""{"displayFieldName":"","features":[{"attributes":{"TRAIL_NAME":"Test Trail","PERMITTED_USES":null},"geometry":{"paths":[[[-79.01,43.995],[-78.99,43.997]]]}}]}""".byteInputStream(), SOURCES[Layer.TRAILS]!![0], e)); assertEquals("Test Trail", e[0].name)
        assertTrue(d.readEsri("""{"features":[{"attributes":{"OBJECTID":5},"geometry":{"rings":[[[-79.0,44.0],[-78.99,44.0],[-78.99,44.01],[-79.0,44.0]]]}}],"exceededTransferLimit":true}""".byteInputStream(), SOURCES[Layer.CROWN]!![0], e))
        val box = Area(43.99, -79.02, 44.01, -78.98); val i = MapIndex(s.map { it.second } + e, box); val g = Drawer(); val (x, y) = worldX(-79.0075).ushr(16) to worldY(44.0045).ushr(16); val b = g.draw(i, 14, x, y)
        val u = (worldX(-79.0085) - (x shl 16)) shr 8; val v = (worldY(44.0045) - (y shl 16)) shr 8; val p = b.getPixel(u, v) and 0xFFFFFF; assertTrue("lake colour %06x".format(p), p == 0x9CC8E6 || (p and 255) > 0x60); assertEquals(TILE_BYTES, g.tile(i, 14, x, y).size); picture("hand", i.all, box, 14)
    }
    @Test fun realServers() {
        // Haliburton, a small piece with bush roads, Crown land and trails
        val box = Area(45.10, -78.75, 45.20, -78.60); val all = ArrayList<Shape>()
        fun look(what: String, f: (MutableList<Shape>) -> Unit) { val t = System.currentTimeMillis(); val got = ArrayList<Shape>(); try { f(got); Log.i("Hail", "LIVE $what: ${got.size} in ${System.currentTimeMillis() - t} ms, ${got.groupingBy { it.kind }.eachCount()}, ${got.mapNotNull { it.name }.take(4)}") } catch (e: Exception) { Log.w("Hail", "LIVE $what FAILED: $e") }; all += got }
        look("ways") { d.osm(askWays(box), false, HashSet(), it) }; look("areas") { d.osm(askAreas(box), false, HashSet(), it) }; look("sled") { d.osm(askSled(box), true, HashSet(), it) }
        for ((n, a) in listOf("Muskoka" to Area(45.0, -79.6, 45.4, -79.0), "Sudbury to North Bay" to Area(46.0, -81.2, 46.8, -79.2), "Quebec" to Area(46.5, -73.5, 47.0, -72.5))) { val t = ArrayList<Shape>(); try { d.osm(askSled(a), true, HashSet(), t); val o = t.size; if (n != "Quebec") d.ontario(SOURCES[Layer.TRAILS]!![0], a, t); Log.i("Hail", "LIVE sled, $n: osm $o, all ${t.groupingBy { it.kind }.eachCount()}, ${t.filter { it.kind == "sled" }.mapNotNull { it.name }.distinct().take(5)}") } catch (e: Exception) { Log.w("Hail", "LIVE sled, $n FAILED: $e") } }
        for ((l, s) in SOURCES) for ((n, q) in s.withIndex()) look("$l $n") { d.ontario(q, box, it) }
        if (all.isEmpty()) return; for (z in listOf(12, 14, 15)) picture("live-$z", all, box, z); val t = System.currentTimeMillis(); val i = MapIndex(all, box); val g = Drawer(); var n = 0; var b = 0; for (z in FIRST_ZOOM..14) for (x in box.columns(z)) for (y in box.rows(z)) { b += pack(g.tile(i, z, x, y)).size; n++ }; Log.i("Hail", "LIVE $n tiles in ${System.currentTimeMillis() - t} ms, ${b / n} bytes each")
    }
}
