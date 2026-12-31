package com.hail915.app

import android.content.ContentValues
import android.content.Context
import android.database.sqlite.SQLiteDatabase
import android.database.sqlite.SQLiteOpenHelper

data class Text(val id: Long, val number: Int, val seq: Int, val state: Sent, val at: Long, val text: String)

/** Every text the app has seen. The Hail itself keeps only the last 150. */
class Store(c: Context) : SQLiteOpenHelper(c, "hail.db", null, 1) {
    private val seen = HashSet<Long>()       // rows the Hail has named since this connection began
    override fun onCreate(db: SQLiteDatabase) {
        db.execSQL("CREATE TABLE text(id INTEGER PRIMARY KEY, hail INTEGER, number INTEGER, seq INTEGER, state INTEGER, at INTEGER, body TEXT)")
        db.execSQL("CREATE INDEX byNumber ON text(hail, number, at)")
    }
    override fun onUpgrade(db: SQLiteDatabase, old: Int, new: Int) {}
    fun newConnection() = seen.clear()

    /** True when the text is new here. */
    fun put(hail: Int, m: Wired, now: Long): Boolean {
        val db = writableDatabase; val incoming = m.state == Sent.INCOMING
        fun find(where: String, vararg a: String) = db.rawQuery("SELECT id FROM text WHERE hail=? AND number=? AND state${if (incoming) "=0" else ">0"} AND body=? AND $where ORDER BY id", arrayOf(hail.toString(), m.number.toString(), m.text, *a)).use { c -> generateSequence { if (c.moveToNext()) c.getLong(0) else null }.toList() }
        // A Hail that was switched off gives texts that are still waiting a new sequence number.
        val row = find("seq=?", m.seq.toString()).lastOrNull() ?: if (m.old && m.state == Sent.WAITING) find("state=1").firstOrNull { it !in seen } else null
        val v = ContentValues().apply { put("seq", m.seq); put("state", m.state.ordinal) }
        if (row != null) { db.update("text", v, "id=?", arrayOf(row.toString())); seen += row; return false }
        val told = m.epoch * 1000; v.put("hail", hail); v.put("number", m.number); v.put("body", m.text); v.put("at", if (told in 1_700_000_000_000..now) told else now)
        seen += db.insert("text", null, v); return true
    }
    fun chat(hail: Int, number: Int, limit: Int = 500): List<Text> = list("number=$number ORDER BY id DESC LIMIT $limit", hail).reversed()
    fun last(hail: Int): Map<Int, Text> = list("id IN (SELECT MAX(id) FROM text WHERE hail=$hail GROUP BY number)", hail).associateBy { it.number }
    fun forget(hail: Int, number: Int) { writableDatabase.delete("text", "hail=? AND number=?", arrayOf(hail.toString(), number.toString())) }
    private fun list(where: String, hail: Int) = readableDatabase.rawQuery("SELECT id, number, seq, state, at, body FROM text WHERE hail=$hail AND $where", null).use { c ->
        List(c.count) { c.moveToNext(); Text(c.getLong(0), c.getInt(1), c.getInt(2), Sent.entries[c.getInt(3)], c.getLong(4), c.getString(5)) }
    }
}
