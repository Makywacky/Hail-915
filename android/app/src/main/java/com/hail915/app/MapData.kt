package com.hail915.app

import android.util.JsonReader
import android.util.JsonToken
import java.io.IOException
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import java.util.zip.GZIPInputStream

// Fetches map data over the internet. Both kinds of server send JSON, read piece by piece because it can be very long.

class Stopped : Exception()
class ServerBusy(m: String) : IOException(m)

class MapData(private val agent: String, private val going: () -> Boolean) {
    // free for apps, see https://wiki.openstreetmap.org/wiki/Overpass_API. The main server is not meant for apps.
    private val servers = listOf("https://overpass.private.coffee/api/interpreter", "https://ovp.dresel.systems/api-na/interpreter")

    private fun <T> open(url: String, body: String?, read: (InputStream) -> T): T {
        val c = URL(url).openConnection() as HttpURLConnection
        try {
            c.connectTimeout = 20000; c.readTimeout = 200000; c.setRequestProperty("User-Agent", agent); c.setRequestProperty("Accept-Encoding", "gzip")
            if (body != null) { c.requestMethod = "POST"; c.doOutput = true; c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded"); c.outputStream.use { it.write(("data=" + URLEncoder.encode(body, "UTF-8")).toByteArray()) } }
            if (c.responseCode != 200) throw ServerBusy("The map server answered ${c.responseCode}")
            val s = c.inputStream; return read((if (c.contentEncoding == "gzip") GZIPInputStream(s, 65536) else s).buffered(65536))
        } finally { c.disconnect() }
    }
    private fun <T> patient(tries: Int, f: (Int) -> T): T { var n = 0; while (true) { if (!going()) throw Stopped(); try { return f(n) } catch (e: IOException) { if (++n >= tries) throw e; for (i in 0 until 20 * n) { if (!going()) throw Stopped(); Thread.sleep(250) } } catch (e: IllegalStateException) { if (++n >= tries) throw IOException("The map server sent something odd", e) } } }

    fun osm(query: String, sled: Boolean, seen: HashSet<Long>, to: MutableList<Shape>) = patient(5) { n -> val got = ArrayList<Pair<Long, Shape>>(); open(servers[n % servers.size], query) { readOsm(it, sled, got) }; for ((id, s) in got) if (seen.add(id)) to += s }
    fun readOsm(s: InputStream, sled: Boolean, to: MutableList<Pair<Long, Shape>>) {
        val j = JsonReader(s.reader()); j.beginObject()
        while (j.hasNext()) when (j.nextName()) {
            "elements" -> { j.beginArray(); while (j.hasNext()) { if (!going()) throw Stopped(); element(j, sled)?.let { to += it } }; j.endArray() }
            "remark" -> { val r = j.nextString(); if ("error" in r) throw ServerBusy(r.take(120)) }
            else -> j.skipValue()
        }
        j.endObject()
    }
    private fun geometry(j: JsonReader): IntArray {
        var a = IntArray(32); var n = 0; j.beginArray()
        while (j.hasNext()) { if (j.peek() == JsonToken.NULL) { j.nextNull(); continue }; var la = 0.0; var lo = 0.0; j.beginObject(); while (j.hasNext()) when (j.nextName()) { "lat" -> la = j.nextDouble(); "lon" -> lo = j.nextDouble(); else -> j.skipValue() }; j.endObject(); if (n + 2 > a.size) a = a.copyOf(a.size * 2); a[n++] = worldX(lo); a[n++] = worldY(la) }
        j.endArray(); return a.copyOf(n)
    }
    private fun element(j: JsonReader, sled: Boolean): Pair<Long, Shape>? {
        var type = ""; var id = 0L; var la = 0.0; var lo = 0.0; var g: IntArray? = null; val parts = ArrayList<IntArray>(); val t = HashMap<String, String>()
        j.beginObject(); while (j.hasNext()) when (j.nextName()) {
            "type" -> type = j.nextString(); "id" -> id = j.nextLong(); "lat" -> la = j.nextDouble(); "lon" -> lo = j.nextDouble(); "geometry" -> g = geometry(j)
            "tags" -> { j.beginObject(); while (j.hasNext()) t[j.nextName()] = j.nextString(); j.endObject() }
            "members" -> { j.beginArray(); while (j.hasNext()) { j.beginObject(); while (j.hasNext()) if (j.nextName() == "geometry") parts += geometry(j) else j.skipValue(); j.endObject() }; j.endArray() }
            else -> j.skipValue()
        }; j.endObject()
        val name = t["name"]?.take(40); val key = id * 4 + when (type) { "way" -> 1; "relation" -> 2; else -> 0 }
        if (type == "node") { val k = t["place"] ?: when { t["natural"] == "peak" -> "peak"; t["leisure"] == "slipway" -> "slipway"; t["amenity"] == "fuel" -> "fuel"; t["amenity"] == "shelter" || t["tourism"]?.endsWith("hut") == true -> "shelter"; t["tourism"] == "camp_site" -> "camp" ; else -> return null }; return key to Shape(k, name, listOf(intArrayOf(worldX(lo), worldY(la)))) }
        if (type == "way") g?.let { parts += it }; if (parts.isEmpty() || parts.sumOf { it.size } < 4) return null
        if (sled) return key to Shape(if (t["atv"] in setOf("designated", "yes") && t["snowmobile"].let { it == null || it == "no" } && t["piste:type"] == null) "atv" else "sled", name, parts)
        val h = t["highway"]?.removeSuffix("_link")
        if (h != null) return if (t["area"] == "yes") null else key to Shape(if (h == "steps") "footway" else if (h == "road") "unclassified" else h, name ?: t["ref"], parts)
        t["railway"]?.let { return key to Shape("rail", null, parts) }
        val n = t["natural"]; val l = t["leisure"]; val u = t["landuse"]; if (n == null && l == null && u == null) return t["waterway"]?.let { key to Shape(it, name, parts) }
        val k = when { n == "water" || u == "reservoir" || u == "basin" -> "water"; n == "wetland" -> "wet"; n == "wood" || n == "scrub" || u == "forest" -> "wood"; l != null || u in setOf("grass", "meadow", "recreation_ground", "cemetery") -> "park"; else -> "built" }
        val r = rings(parts); return if (r.isEmpty()) null else key to Shape(k, name.takeIf { k == "water" || l == "park" || l == "nature_reserve" }, r, true)
    }

    /** One of Ontario's open layers, 500 things at a time. */
    fun ontario(s: Source, b: Area, to: MutableList<Shape>) { var from = 0; while (true) { var more = false; val got = ArrayList<Shape>(); patient(4) { got.clear(); open(askOntario(s, b, from), null) { more = readEsri(it, s, got) } }; to += got; from += 500; if (!more || from > 100000) return } }
    fun readEsri(s: InputStream, src: Source, to: MutableList<Shape>): Boolean {
        var more = false; var n = 0; val j = JsonReader(s.reader()); j.beginObject()
        while (j.hasNext()) when (j.nextName()) {
            "exceededTransferLimit" -> more = j.nextBoolean(); "error" -> { j.skipValue(); throw ServerBusy("Ontario's map server refused") }
            "features" -> { j.beginArray(); while (j.hasNext()) { if (!going()) throw Stopped(); n++; feature(j, src)?.let { to += it } }; j.endArray() }
            else -> j.skipValue()
        }; j.endObject(); return more || n >= 500
    }
    private fun feature(j: JsonReader, src: Source): Shape? {
        val a = HashMap<String, String>(); val parts = ArrayList<IntArray>(); j.beginObject()
        while (j.hasNext()) when (j.nextName()) {
            "attributes" -> { j.beginObject(); while (j.hasNext()) { val k = j.nextName(); if (j.peek() == JsonToken.NULL) j.nextNull() else a[k.uppercase()] = j.nextString() }; j.endObject() }
            "geometry" -> if (j.peek() == JsonToken.NULL) j.nextNull() else { j.beginObject(); while (j.hasNext()) { val k = j.nextName(); if (k != "paths" && k != "rings") { j.skipValue(); continue }; j.beginArray(); while (j.hasNext()) { var p = IntArray(32); var n = 0; j.beginArray(); while (j.hasNext()) { j.beginArray(); val x = j.nextDouble(); val y = j.nextDouble(); while (j.hasNext()) j.skipValue(); j.endArray(); if (n + 2 > p.size) p = p.copyOf(p.size * 2); p[n++] = worldX(x); p[n++] = worldY(y) }; j.endArray(); if (n >= 4) parts += p.copyOf(n) }; j.endArray() }; j.endObject() }
            else -> j.skipValue()
        }; j.endObject(); if (parts.isEmpty()) return null
        val name = when (src.kind) { "trail" -> a["TRAIL_NAME"]; "lot" -> { val lot = a.entries.firstOrNull { it.key.startsWith("LOT_ID") }?.value; val con = a.entries.firstOrNull { it.key.startsWith("CONCESSION") }?.value; listOfNotNull(lot, con).joinToString(" ").ifEmpty { null } }; else -> null }
        val uses = a["PERMITTED_USES"].orEmpty().lowercase(); val kind = if (src.kind != "trail") src.kind else if ("snowmobil" in uses) "sled" else if ("atv" in uses || "terrain" in uses || "motor" in uses.replace("non-motor", "").replace("non motor", "")) "atv" else "trail"
        return Shape(kind, name?.take(40), parts, src.area)
    }
}
