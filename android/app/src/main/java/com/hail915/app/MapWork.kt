package com.hail915.app

import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.util.zip.CRC32
import java.util.zip.ZipInputStream
import javax.xml.parsers.SAXParserFactory
import kotlin.math.*

// Maps for the Hail, the part without Android: areas, tiles, colours, packing, and reading GPX and KML files.
// The world is a square of 2^30 units, x to the east from 180 W, y to the south from 85 N.

const val WORLD = 1 shl 30
const val TILE_BYTES = 512 + 65536
fun worldX(lon: Double) = ((lon / 360 + .5) * WORLD).roundToLong().coerceIn(0, WORLD - 1L).toInt()
fun worldY(lat: Double): Int { val s = sin(Math.toRadians(lat.coerceIn(-85.05, 85.05))); return ((.5 - ln((1 + s) / (1 - s)) / (4 * PI)) * WORLD).roundToLong().coerceIn(0, WORLD - 1L).toInt() }

data class Area(val south: Double, val west: Double, val north: Double, val east: Double) {
    val km2 get() = (north - south) * 111.2 * (east - west) * 111.3 * cos(Math.toRadians((north + south) / 2))
    fun touches(o: Area) = south < o.north && north > o.south && west < o.east && east > o.west
    fun columns(z: Int) = (worldX(west) ushr (30 - z))..(worldX(east) ushr (30 - z))
    fun rows(z: Int) = (worldY(north) ushr (30 - z))..(worldY(south) ushr (30 - z))
    fun tiles(zooms: IntRange) = zooms.sumOf { z -> columns(z).count().toLong() * rows(z).count() }
    /** Pieces of at most this many degrees, so that no single request is too large. */
    fun split(step: Double): List<Area> { val r = ceil((north - south) / step - 1e-9).toInt().coerceAtLeast(1); val c = ceil((east - west) / step - 1e-9).toInt().coerceAtLeast(1); return (0 until r).flatMap { i -> (0 until c).map { k -> Area(south + (north - south) * i / r, west + (east - west) * k / c, south + (north - south) * (i + 1) / r, west + (east - west) * (k + 1) / c) } } }
}
val ONTARIO = Area(41.6, -95.2, 56.9, -74.3)
const val FIRST_ZOOM = 9; const val MOST_TILES = 6000L

enum class Layer(val title: String, val about: String, val ontario: Boolean = false) {
    BASE("Roads, trails and water", "OpenStreetMap, with bush roads and paths"),
    SLED("Snowmobile and ATV routes", "Blue and orange, as marked in OpenStreetMap"),
    TRAILS("Ontario trails", "The province's trail network. Blue where sleds may go", true),
    CROWN("Crown land", "Public land in yellow", true),
    LEASED("Crown land in use", "Leases and permits, striped", true),
    LOTS("Lots and concessions", "Old survey lines. They do not show who owns what", true),
    MINE("My own tracks", "GPX, KML or KMZ files you add"),
}

/** One thing on the map: lines, areas or a point, with coordinates as x, y, x, y. */
class Shape(val kind: String, val name: String?, val lines: List<IntArray>, val area: Boolean = false) {
    var x0 = Int.MAX_VALUE; var y0 = Int.MAX_VALUE; var x1 = 0; var y1 = 0; val points: Int
    init { var n = 0; for (l in lines) { n += l.size / 2; for (i in l.indices step 2) { x0 = min(x0, l[i]); x1 = max(x1, l[i]); y0 = min(y0, l[i + 1]); y1 = max(y1, l[i + 1]) } }; points = n }
}

/** Joins pieces of outlines that share their ends into closed rings. */
fun rings(pieces: List<IntArray>): List<IntArray> {
    val out = ArrayList<IntArray>(); val open = LinkedHashSet<Int>(); val ends = HashMap<Long, MutableList<Int>>(); fun key(a: IntArray, i: Int) = a[i].toLong() shl 32 or a[i + 1].toLong()
    for ((n, p) in pieces.withIndex()) { if (p.size < 4) continue; if (key(p, 0) == key(p, p.size - 2)) out += p else { open += n; ends.getOrPut(key(p, 0)) { ArrayList() } += n; ends.getOrPut(key(p, p.size - 2)) { ArrayList() } += n } }
    while (open.isNotEmpty()) {
        val first = open.first(); open -= first; val run = ArrayList<IntArray>(); run += pieces[first]; val start = key(pieces[first], 0); var end = key(pieces[first], pieces[first].size - 2)
        while (end != start) { val n = ends[end]?.firstOrNull { it in open } ?: break; open -= n; var p = pieces[n]; if (key(p, 0) != end) p = IntArray(p.size) { i -> val k = p.size / 2 - 1 - i / 2; pieces[n][k * 2 + i % 2] }; run += p; end = key(p, p.size - 2) }
        val all = IntArray(run.sumOf { it.size }); var at = 0; for (r in run) { r.copyInto(all, at); at += r.size }; if (all.size >= 6) out += all
    }
    return out
}

/** Cuts an area to a rectangle, so a huge lake is not drawn whole for every tile. */
fun clip(ring: IntArray, x0: Int, y0: Int, x1: Int, y1: Int): IntArray {
    var a = ring; for (side in 0..3) {
        if (a.size < 6) return IntArray(0); val o = IntArray(a.size * 2 + 4); var n = 0; val lim = when (side) { 0 -> x0; 1 -> x1; 2 -> y0; else -> y1 }; val c = if (side < 2) 0 else 1; fun inside(i: Int) = if (side % 2 == 0) a[i + c] >= lim else a[i + c] <= lim
        var p = a.size - 2; for (i in a.indices step 2) { val q = inside(i); if (q != inside(p)) { val t = (lim - a[p + c]).toDouble() / (a[i + c] - a[p + c]); val v = (a[p + 1 - c] + t * (a[i + 1 - c] - a[p + 1 - c])).roundToInt(); o[n + c] = lim; o[n + 1 - c] = v; n += 2 }; if (q) { o[n] = a[i]; o[n + 1] = a[i + 1]; n += 2 }; p = i }
        a = o.copyOf(n)
    }
    return if (a.size < 6) IntArray(0) else a
}

/** 256 colours for one tile. The Hail's screen shows 16-bit colours, so nothing finer is looked at. */
fun reduce(argb: IntArray): ByteArray {
    val out = ByteArray(TILE_BYTES); val count = IntArray(65536); val c = IntArray(65536) { val p = argb[it]; (p ushr 19 and 31 shl 11) or (p ushr 10 and 63 shl 5) or (p ushr 3 and 31) }; for (v in c) count[v]++
    val used = (0..65535).filter { count[it] > 0 }.toIntArray(); val to = IntArray(65536); val pal = IntArray(256)
    if (used.size <= 256) used.forEachIndexed { i, v -> to[v] = i; pal[i] = v } else {
        // the most common 200 colours stay exactly as they are, the rest is divided at the middle of its widest side
        val by = used.sortedByDescending { count[it] }; for (i in 0 until 200) { to[by[i]] = i; pal[i] = by[i] }
        fun part(v: Int, k: Int) = when (k) { 0 -> v ushr 11; 1 -> (v ushr 5 and 63) / 2; else -> v and 31 }
        val boxes = arrayListOf(by.subList(200, by.size)); while (boxes.size < 56) { var best = -1; var side = 0; var wide = 0; for ((i, b) in boxes.withIndex()) for (k in 0..2) { val w = b.maxOf { part(it, k) } - b.minOf { part(it, k) }; if (w > wide) { wide = w; best = i; side = k } }; if (best < 0) break; val s = boxes[best].sortedBy { part(it, side) }; boxes[best] = s.subList(0, s.size / 2); boxes += s.subList(s.size / 2, s.size) }
        boxes.forEachIndexed { i, b -> var n = 0L; val sum = LongArray(3); for (v in b) { val w = count[v]; n += w; sum[0] += (v ushr 11).toLong() * w; sum[1] += (v ushr 5 and 63).toLong() * w; sum[2] += (v and 31).toLong() * w; to[v] = 200 + i }; pal[200 + i] = ((sum[0] + n / 2) / n shl 11 or ((sum[1] + n / 2) / n shl 5) or ((sum[2] + n / 2) / n)).toInt() }
    }
    for (i in 0..255) { out[i * 2] = pal[i].toByte(); out[i * 2 + 1] = (pal[i] ushr 8).toByte() }; for (i in c.indices) out[512 + i] = to[c[i]].toByte(); return out
}

/** The same packing as firmware/hail915/src/core/maps.h. */
fun pack(a: ByteArray): ByteArray {
    val o = ByteArrayOutputStream(); var from = 0; var i = 0; fun plain(to: Int) { var k = from; while (k < to) { val n = min(128, to - k); o.write(n - 1); o.write(a, k, n); k += n } }
    while (i < a.size) { var j = i + 1; while (j < a.size && a[j] == a[i] && j - i < 32771) j++; if (j - i >= 4) { plain(i); val n = j - i - 4; o.write(128 or (n ushr 8)); o.write(n); o.write(a[i].toInt()); from = j }; i = j }
    plain(a.size); return o.toByteArray()
}
fun crc(b: ByteArray) = CRC32().run { update(b); value.toInt() }

// ---------------------------------------------------------------- what to ask the servers
private fun Area.osm() = String.format(java.util.Locale.ROOT, "%.6f,%.6f,%.6f,%.6f", south, west, north, east)
private const val WET = "[\"natural\"~\"^(water|wood|scrub|wetland)$\"]"; private const val LAND = "[\"landuse\"~\"^(forest|reservoir|basin|grass|meadow|recreation_ground|cemetery|residential|industrial|commercial|retail)$\"]"; private const val FUN = "[\"leisure\"~\"^(park|garden|golf_course|nature_reserve|pitch)$\"]"
/** Roads, paths, streams, small areas, names. */
fun askWays(b: Area) = "[out:json][timeout:120];(way[\"highway\"][\"footway\"!~\"^(sidewalk|crossing)$\"][\"service\"!~\"^(driveway|parking_aisle)$\"](B);way[\"railway\"~\"^(rail|light_rail|tram)$\"](B);way[\"waterway\"~\"^(river|canal|stream)$\"](B);way$WET(B);way$LAND(B);way$FUN(B););out tags geom qt;(node[\"place\"~\"^(city|town|suburb|village|neighbourhood|hamlet|locality)$\"](B);node[\"natural\"=\"peak\"](B);node[\"tourism\"~\"^(camp_site|wilderness_hut|alpine_hut)$\"](B);node[\"leisure\"=\"slipway\"](B);node[\"amenity\"~\"^(fuel|shelter)$\"](B););out;".replace("B)", b.osm() + ")")
/** Large lakes, forests and parks made of many pieces. */
fun askAreas(b: Area) = "[out:json][timeout:180];(relation[\"type\"=\"multipolygon\"]$WET(B);relation[\"type\"=\"multipolygon\"]$LAND(B);relation[\"type\"=\"multipolygon\"]$FUN(B););out geom;".replace("B)", b.osm() + ")")
fun askSled(b: Area) = "[out:json][timeout:120];relation[\"type\"=\"route\"][\"route\"~\"^(snowmobile|atv|ohv|motorcycle|4wd)$\"](B)->.r;(way(r.r)(B);way[\"snowmobile\"~\"^(designated|yes|official|permissive)$\"](B);way[\"piste:type\"=\"snowmobile\"](B);way[\"highway\"][\"atv\"~\"^(designated|yes)$\"](B););out tags geom qt;".replace("B)", b.osm() + ")")
private const val LIO = "https://ws.lioservices.lrc.gov.on.ca/arcgis2/rest/services/LIO_OPEN_DATA"
data class Source(val url: String, val fields: String, val kind: String, val area: Boolean)
val SOURCES = mapOf(
    Layer.TRAILS to listOf(Source("$LIO/LIO_Open04/MapServer/19", "TRAIL_NAME,PERMITTED_USES", "trail", false)),
    Layer.CROWN to listOf(Source("$LIO/LIO_Open08/MapServer/34", "", "crown", true), Source("$LIO/LIO_Open08/MapServer/32", "", "crown", true)),
    Layer.LEASED to listOf(Source("$LIO/LIO_Open08/MapServer/33", "", "leased", true)),
    Layer.LOTS to listOf(Source("$LIO/LIO_Open06/MapServer/2", "*", "lot", true)),
)
fun askOntario(s: Source, b: Area, from: Int) = s.url + "/query?where=1%3D1&geometry=" + String.format(java.util.Locale.ROOT, "%.6f,%.6f,%.6f,%.6f", b.west, b.south, b.east, b.north) + "&geometryType=esriGeometryEnvelope&inSR=4326&spatialRel=esriSpatialRelIntersects&returnGeometry=true&outSR=4326&geometryPrecision=6&maxAllowableOffset=0.00003&orderByFields=OBJECTID&outFields=${s.fields.ifEmpty { "OBJECTID" }}&resultOffset=$from&resultRecordCount=500&f=json"

// ---------------------------------------------------------------- files from other apps
/** Tracks and waypoints from a GPX, KML or KMZ file. */
fun readTracks(file: String, s: InputStream): List<Shape> {
    if (file.endsWith(".kmz", true)) { val z = ZipInputStream(s); while (true) { val e = z.nextEntry ?: return emptyList(); if (e.name.endsWith(".kml", true)) return readTracks("a.kml", z) } }
    val out = ArrayList<Shape>(); val at = ArrayList<Int>(); val text = StringBuilder(); var name: String? = null; val inside = ArrayDeque<String>(); var parts = ArrayList<IntArray>(); var point: IntArray? = null
    fun add(lat: Double?, lon: Double?) { if (lat != null && lon != null && abs(lat) <= 90 && abs(lon) <= 180) { at += worldX(lon); at += worldY(lat) } }
    fun cut() { if (at.size >= 4) parts += at.toIntArray(); at.clear() }
    fun done() { cut(); if (parts.isNotEmpty()) out += Shape("mine", name, parts); point?.let { out += Shape("mark", name, listOf(it)) }; parts = ArrayList(); point = null; name = null }
    val f = SAXParserFactory.newInstance().apply { isNamespaceAware = false }
    f.newSAXParser().parse(s, object : org.xml.sax.helpers.DefaultHandler() {
        override fun resolveEntity(a: String?, b: String?) = org.xml.sax.InputSource(java.io.StringReader(""))        // never fetch anything a file points to
        override fun startElement(u: String?, l: String?, q: String, a: org.xml.sax.Attributes) {
            val n = q.substringAfter(':'); text.clear(); inside.addLast(n)
            when (n) { "trk", "rte", "Placemark" -> { done() }; "wpt" -> { done(); add(a.getValue("lat")?.toDoubleOrNull(), a.getValue("lon")?.toDoubleOrNull()); if (at.size == 2) point = at.toIntArray(); at.clear() }; "trkpt", "rtept" -> add(a.getValue("lat")?.toDoubleOrNull(), a.getValue("lon")?.toDoubleOrNull()) }
        }
        override fun characters(c: CharArray, i: Int, n: Int) { text.append(c, i, n) }
        override fun endElement(u: String?, l: String?, q: String) {
            val n = q.substringAfter(':'); inside.removeLastOrNull(); val up = inside.lastOrNull()
            when (n) {
                "name" -> if (up == "trk" || up == "rte" || up == "wpt" || up == "Placemark") name = text.toString().trim().take(40).ifEmpty { null }
                "coordinates" -> { for (p in text.split(Regex("\\s+"))) { val v = p.split(','); if (v.size >= 2) add(v[1].toDoubleOrNull(), v[0].toDoubleOrNull()) }; if (at.size == 2) { point = at.toIntArray(); at.clear() } else cut() }
                "coord" -> { val v = text.trim().split(' '); if (v.size >= 2) add(v[1].toDoubleOrNull(), v[0].toDoubleOrNull()) }
                "trkseg", "Track" -> cut(); "trk", "rte", "wpt", "Placemark" -> done()
            }
            text.clear()
        }
    })
    return out
}
