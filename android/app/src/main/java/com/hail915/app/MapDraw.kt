package com.hail915.app

import android.graphics.*
import kotlin.math.*

/** Draws tiles in the same style as firmware/tools/make_map.py, with the extra layers on top. One Drawer per thread. */
class MapIndex(shapes: List<Shape>, box: Area) {
    val all = shapes; private val cells = HashMap<Long, ArrayList<Shape>>()
    init {
        val cols = box.columns(Z); val rows = box.rows(Z); val size = 1 shl (30 - Z); val m = size / 6
        for (s in shapes) for (x in max(cols.first, (s.x0 - m).coerceAtLeast(0) ushr (30 - Z))..min(cols.last, (s.x1.toLong() + m).toInt() ushr (30 - Z))) for (y in max(rows.first, (s.y0 - m).coerceAtLeast(0) ushr (30 - Z))..min(rows.last, (s.y1.toLong() + m).toInt() ushr (30 - Z))) {
            val small = if (!s.area || s.points < 300) s else { val l = s.lines.map { clip(it, x * size - m, y * size - m, (x + 1) * size + m, (y + 1) * size + m) }.filter { it.size >= 6 }; if (l.isEmpty()) continue; Shape(s.kind, s.name, l, true) }
            cells.getOrPut(x.toLong() shl 32 or y.toLong()) { ArrayList() } += small
        }
    }
    fun at(z: Int, x: Int, y: Int): List<Shape> { if (z >= Z) return cells[(x ushr (z - Z)).toLong() shl 32 or (y ushr (z - Z)).toLong()] ?: emptyList(); val s = 1 shl (30 - z); val m = s / 6; return all.filter { it.x1 >= x * s - m && it.x0 <= (x + 1L) * s + m && it.y1 >= y * s - m && it.y0 <= (y + 1L) * s + m } }
    private companion object { const val Z = 13 }
}

private class Road(val from: Int, val color: Int, val width: Float)
private val ROADS = mapOf("motorway" to Road(9, 0xE9824F, 5f), "trunk" to Road(9, 0xEE9A5E, 5f), "primary" to Road(10, 0xF3B96B, 4f), "secondary" to Road(11, 0xF7D98C, 3.4f), "tertiary" to Road(12, 0xFFFFFF, 3f), "unclassified" to Road(12, 0xFFFFFF, 2.4f), "residential" to Road(13, 0xFFFFFF, 2.4f), "living_street" to Road(14, 0xFFFFFF, 2f), "service" to Road(14, 0xFFFFFF, 1.4f), "pedestrian" to Road(14, 0xF4EFE6, 2f), "track" to Road(12, 0x9A6B2F, 1.3f), "path" to Road(13, 0x8A5A24, 1f), "footway" to Road(14, 0xB98F6B, .8f), "cycleway" to Road(14, 0x7F9AC4, .9f), "bridleway" to Road(13, 0x8A5A24, 1f))
private val PLACES = mapOf("city" to (8 to 19f), "town" to (10 to 16f), "suburb" to (12 to 13f), "village" to (12 to 13f), "neighbourhood" to (14 to 12f), "hamlet" to (13 to 12f), "locality" to (14 to 12f))
private val SPOTS = mapOf("peak" to (0x7A5230 to "▲"), "camp" to (0x2F7D3B to "Camp"), "slipway" to (0x2468A8 to "Boat launch"), "fuel" to (0xB23A2E to "Fuel"), "shelter" to (0x7A5230 to "Shelter"), "mark" to (0xC2185B to ""))
private val AREAS = listOf(Triple("built", 10, 0xE0DBD0), Triple("wood", 9, 0xBBD6A5), Triple("park", 11, 0xCBE3B4), Triple("wet", 11, 0xC5DBCB), Triple("water", 9, 0x9CC8E6))

class Drawer {
    private val b = Bitmap.createBitmap(256, 256, Bitmap.Config.ARGB_8888); private val g = Canvas(b); private val path = Path(); private val px = IntArray(65536)
    private val p = Paint(Paint.ANTI_ALIAS_FLAG).apply { strokeCap = Paint.Cap.ROUND; strokeJoin = Paint.Join.ROUND }
    private var z = 0; private var x0 = 0; private var y0 = 0; private var k = 0f
    private val used = ArrayList<RectF>()

    private fun trace(s: Shape, close: Boolean) {
        path.rewind(); path.fillType = Path.FillType.EVEN_ODD
        for (l in s.lines) { var lx = 0f; var ly = 0f; for (i in l.indices step 2) { val x = (l[i] - x0) * k; val y = (l[i + 1] - y0) * k; if (i == 0) path.moveTo(x, y) else if (abs(x - lx) + abs(y - ly) > .7f || i == l.size - 2) path.lineTo(x, y) else continue; lx = x; ly = y }; if (close) path.close() }
    }
    private fun fill(c: Int, alpha: Int = 255) { p.style = Paint.Style.FILL; p.shader = null; p.pathEffect = null; p.color = c or (alpha shl 24); g.drawPath(path, p) }
    private fun line(c: Int, w: Float, dash: FloatArray? = null, alpha: Int = 255) { p.style = Paint.Style.STROKE; p.shader = null; p.pathEffect = dash?.let { DashPathEffect(it, 0f) }; p.strokeWidth = w; p.color = c or (alpha shl 24); g.drawPath(path, p); p.pathEffect = null }
    private fun label(s: String, x: Float, y: Float, size: Float, angle: Float = 0f, bold: Boolean = false, color: Int = 0x3A3F3D) {
        p.pathEffect = null; p.typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT; p.textSize = size; p.textAlign = Paint.Align.CENTER; g.save(); g.translate(x, y); g.rotate(angle)
        p.style = Paint.Style.STROKE; p.strokeWidth = 3f; p.color = 0xFFFBFAF6.toInt(); g.drawText(s, 0f, size * .36f, p); p.style = Paint.Style.FILL; p.color = color or (255 shl 24); g.drawText(s, 0f, size * .36f, p); g.restore()
    }
    private fun width(s: String, size: Float) = p.run { textSize = size; typeface = Typeface.DEFAULT; measureText(s) }
    private fun free(x: Float, y: Float, w: Float, h: Float): Boolean { val r = RectF(x - w, y - h, x + w, y + h); if (r.left < 1 || r.top < 1 || r.right > 255 || r.bottom > 255 || used.any { RectF.intersects(it, r) }) return false; used += r; return true }
    /** The name along the longest straight piece, if it fits inside this tile. */
    private fun along(s: Shape, size: Float, color: Int) {
        val n = s.name ?: return; var best = 0f; var ax = 0f; var ay = 0f; var bx = 0f; var by = 0f
        for (l in s.lines) { var i = 0; while (i + 3 < l.size) { val x = (l[i] - x0) * k; val y = (l[i + 1] - y0) * k; var j = i + 2; while (j + 3 < l.size && hypot((l[j] - x0) * k - x, (l[j + 1] - y0) * k - y) < 40) j += 2; val u = (l[j] - x0) * k; val v = (l[j + 1] - y0) * k; val d = hypot(u - x, v - y); if (d > best && (x + u) / 2 in 0f..256f && (y + v) / 2 in 0f..256f) { best = d; ax = x; ay = y; bx = u; by = v }; i += 2 } }
        val w = width(n, size); if (best < min(w * .7f, 60f)) return; var t = atan2(by - ay, bx - ax); if (t > PI / 2) t -= PI.toFloat() else if (t < -PI / 2) t += PI.toFloat(); val x = (ax + bx) / 2; val y = (ay + by) / 2
        if (free(x, y, abs(cos(t)) * w / 2 + 7, abs(sin(t)) * w / 2 + 7)) label(n, x, y, size, Math.toDegrees(t.toDouble()).toFloat(), color = color)
    }
    /** The tile in the Hail's own format. Shapes come in any order. */
    fun tile(index: MapIndex, z: Int, x: Int, y: Int): ByteArray { draw(index, z, x, y); b.getPixels(px, 0, 256, 0, 0, 256, 256); return reduce(px) }
    fun draw(index: MapIndex, z: Int, x: Int, y: Int): Bitmap {
        this.z = z; val size = 1 shl (30 - z); x0 = x * size; y0 = y * size; k = 256f / size; used.clear(); val by = index.at(z, x, y).groupBy { it.kind }; val w = min(1.9f, .55f + (z - 9) * .22f); val tiny = size / 256 * 1.5
        g.drawColor(0xFFEFECE4.toInt())
        fun ground(from: Int, to: Int) { for ((kind, first, color) in AREAS.subList(from, to)) if (z >= first) for (s in by[kind].orEmpty()) if (s.x1 - s.x0 > tiny || s.y1 - s.y0 > tiny) { trace(s, true); fill(color) } }
        ground(0, AREAS.size - 1); for (s in by["crown"].orEmpty()) { trace(s, true); fill(0xFFC933, 74); if (z >= 11) line(0xB78100, 1.1f, alpha = 190) }; ground(AREAS.size - 1, AREAS.size)          // lakes stay blue, also where the Crown owns their bed
        for (s in by["leased"].orEmpty()) { trace(s, true); g.save(); g.clipPath(path); p.style = Paint.Style.STROKE; p.strokeWidth = 1.2f; p.color = 0xB0A8431F.toInt(); var i = -256; while (i < 256) { g.drawLine(i.toFloat(), 256f, i + 256f, 0f, p); i += 8 }; g.restore(); trace(s, true); if (z >= 11) line(0xA8431F, 1.1f) }
        for ((kind, f) in listOf("stream" to 1f, "canal" to 2.2f, "river" to 3.4f)) if (z >= if (kind == "stream") 13 else 10) for (s in by[kind].orEmpty()) { trace(s, false); line(0x9CC8E6, f * w) }
        if (z >= 13) for (s in by["lot"].orEmpty()) { trace(s, true); line(0x6F6A8C, .9f, floatArrayOf(5f, 4f), 200) }
        if (z >= 12) for (s in by["rail"].orEmpty()) { trace(s, false); line(0x9A958C, 1.1f) }
        val roads = ROADS.entries.reversed().filter { it.value.from <= z }
        for ((n, r) in roads) if (r.width > 1.35f && z > 11) for (s in by[n].orEmpty()) { trace(s, false); line(0xB9B09E, r.width * w + if (z < 14) 1f else 1.6f) }
        for ((n, r) in roads) for (s in by[n].orEmpty()) { trace(s, false); val rough = n == "track" || n == "path" || n == "bridleway"; line(r.color, r.width * w, if (rough && z >= 13) (if (n == "track") floatArrayOf(7f, 4f) else floatArrayOf(3f, 4f)) else null) }
        // routes and own tracks, wide enough to find them quickly
        val r = if (z < 12) 1.6f else 2.4f; for ((n, c) in listOf("trail" to 0x8E24AA, "atv" to 0xE65100, "sled" to 0x1565C0, "mine" to 0xD81B60)) for (s in by[n].orEmpty()) { trace(s, false); line(0xFFFFFF, r + 1.6f, alpha = 150); line(c, r, if (n == "mine") null else floatArrayOf(9f, 5f)) }
        for ((kind, look) in PLACES) if (z >= look.first) for (s in by[kind].orEmpty()) { val u = (s.x0 - x0) * k; val v = (s.y0 - y0) * k; if (u in -130f..386f && v in -20f..276f && s.name != null) { used += RectF(u - 60, v - 10, u + 60, v + 10); label(s.name, u, v, look.second, bold = true) } }
        if (z >= 13) for ((kind, look) in SPOTS) for (s in by[kind].orEmpty()) { val u = (s.x0 - x0) * k; val v = (s.y0 - y0) * k; p.style = Paint.Style.FILL; p.color = -1; g.drawCircle(u, v, 5f, p); p.color = look.first or (255 shl 24); g.drawCircle(u, v, 3.6f, p); val n = s.name ?: look.second; if (z >= 14 || kind == "mark") { val m = width(n, 11f); if (n.isNotEmpty() && free(u, v + 13, m / 2 + 3, 7f)) label(n, u, v + 13, 11f, color = look.first) } }
        val said = HashSet<String>(); fun once(s: Shape) = s.name != null && said.add(s.name)
        if (z >= 13) for ((n, c) in listOf("mine" to 0xA3124A, "trail" to 0x6A1B9A, "sled" to 0x0D47A1, "atv" to 0xBF360C)) for (s in by[n].orEmpty()) if (once(s)) along(s, 11f, c)
        if (z >= 14) { for ((n, q) in roads.reversed()) if (q.width >= 2 || n == "track" || n == "path") for (s in by[n].orEmpty()) if (once(s)) along(s, 11f, 0x3A3F3D); for (s in by["river"].orEmpty()) if (once(s)) along(s, 11f, 0x2468A8) }
        if (z >= 12) for (s in by["water"].orEmpty()) if (s.name != null) { val u = ((s.x0 / 2 + s.x1 / 2) - x0) * k; val v = ((s.y0 / 2 + s.y1 / 2) - y0) * k; val m = width(s.name, 11f); if ((s.x1 - s.x0) * k > m * .6f && free(u, v, m / 2 + 3, 8f)) label(s.name, u, v, 11f, color = 0x2468A8) }
        if (z >= 14) for (s in by["lot"].orEmpty()) if (s.name != null) { val m = width(s.name, 10f); val u = ((s.x0 / 2 + s.x1 / 2) - x0) * k; val v = ((s.y0 / 2 + s.y1 / 2) - y0) * k; if ((s.x1 - s.x0) * k > m && free(u, v, m / 2 + 3, 7f)) label(s.name, u, v, 10f, color = 0x5A5580) }
        return b
    }
}
