package com.hail915.app

import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private fun size(tiles: Long) = (tiles * TILE_BYTES / 1_000_000).let { if (it < 1) "under 1 MB" else "$it MB" }

/** Maps for the Hail: download, send, update, remove. area is what the map shows now. */
@Composable fun MapsPage(area: Area, close: () -> Unit) {
    var making by rememberSaveable { mutableStateOf(false) }; BackHandler { if (making) making = false else close() }
    Surface(Modifier.fillMaxSize(), color = Ink) { Column {
        Row(Modifier.fillMaxWidth().padding(6.dp, 10.dp, 12.dp, 4.dp), verticalAlignment = Alignment.CenterVertically) { IconButton({ if (making) making = false else close() }) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "Back") }; Text(if (making) "New map" else "Maps on your Hail", fontSize = 24.sp, fontWeight = FontWeight.SemiBold) }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(20.dp, 6.dp, 20.dp, 24.dp)) {
            Maps.work?.let { w -> Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(16.dp)).background(Card).padding(16.dp).testTag("work")) {
                Text(w.title, fontSize = 18.sp, fontWeight = FontWeight.Medium); if (w.detail.isNotEmpty()) Text(w.detail, color = Dim); Spacer(Modifier.height(12.dp)); if (w.part == null) LinearProgressIndicator(Modifier.fillMaxWidth()) else LinearProgressIndicator({ w.part }, Modifier.fillMaxWidth())
                Text("Keep the app open until it is done.", Modifier.padding(top = 10.dp), color = Dim, fontSize = 13.sp); TextButton({ Maps.stop() }, Modifier.align(Alignment.End)) { Text("Stop") } }; Spacer(Modifier.height(16.dp)) }
            if (making) New(area) { making = false } else {
                if (Maps.work == null) Button({ making = true }, Modifier.fillMaxWidth().height(50.dp)) { Text("Get a map of what's on screen") }
                if (Maps.list.isEmpty()) Text("Move the map to the place you want, then get it here. After that you send it to the Hail, over Wi-Fi.", Modifier.padding(vertical = 16.dp), color = Dim)
                for (m in Maps.list) key(m.id) { One(m) }
                Text("Maps © OpenStreetMap contributors. Contains information licensed under the Open Government Licence – Ontario.", Modifier.padding(top = 20.dp), color = Dim, fontSize = 12.sp)
            }
        }
    } }
}
@Composable private fun One(m: SavedMap) {
    var sure by remember { mutableStateOf(false) }; val free = Maps.work == null
    Column(Modifier.padding(top = 14.dp).fillMaxWidth().clip(RoundedCornerShape(16.dp)).background(Card).padding(16.dp, 14.dp, 8.dp, 6.dp)) {
        Text(m.name, fontSize = 18.sp, fontWeight = FontWeight.Medium); Text((if (m.done) "On your Hail" else if (m.half) "Partly removed" else if (m.sent > 0) "${m.sent * 100L / m.tiles}% sent" else if (m.older) "Updated here, your Hail has the older one" else "Only on this phone") + ", ${size(m.tiles.toLong())}, from ${ago((System.currentTimeMillis() - m.made) / 1000)}", color = if (m.done) Good else Dim, fontSize = 14.sp); Text(m.layers.sortedBy { it.ordinal }.joinToString(", ") { it.title }, Modifier.padding(end = 8.dp), color = Dim, fontSize = 13.sp)
        Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) { TextButton({ Maps.send(m) }, enabled = free) { Text(if (m.done || m.half) "Send again" else if (m.sent > 0) "Go on sending" else "Send to Hail") }; TextButton({ Maps.renew(m) }, enabled = free) { Text("Update") }
            TextButton({ if (!sure) sure = true else if (m.onHail) Maps.send(m, true) else Maps.forget(m) }, enabled = free) { Text(if (sure) "Tap again" else "Remove", color = Bad) } }
    }
}
@Composable private fun New(area: Area, done: () -> Unit) {
    var name by rememberSaveable { mutableStateOf("") }; val inside = area.touches(ONTARIO); var zoom by rememberSaveable { mutableIntStateOf(15) }; var picked by rememberSaveable { mutableStateOf(setOf("BASE", "SLED", "TRAILS", "CROWN")) }
    val files = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { if (it.isNotEmpty()) { Maps.addTracks(it); picked = picked + "MINE" } }
    val tiles = area.tiles(FIRST_ZOOM..zoom); val km = kotlin.math.sqrt(area.km2)
    OutlinedTextField(name, { name = it.take(30) }, Modifier.fillMaxWidth().testTag("map name"), label = { Text("Name") }, singleLine = true); Text("About ${"%.0f".format(area.km2)} km², as shown on the map behind this page.", Modifier.padding(vertical = 10.dp), color = Dim)
    for (l in Layer.entries) if (!l.ontario || inside) Row(Modifier.fillMaxWidth().clickable(l != Layer.BASE) { picked = if (l.name in picked) picked - l.name else picked + l.name }.padding(vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) { Checkbox(l.name in picked, null, enabled = l != Layer.BASE); Column(Modifier.padding(start = 14.dp)) { Text(l.title, fontSize = 16.sp); Text(if (l == Layer.MINE && Maps.tracks.isNotEmpty()) Maps.tracks.joinToString(", ") else l.about, color = Dim, fontSize = 13.sp) } }
    Row { TextButton({ files.launch(arrayOf("*/*")) }) { Text("Add a GPX or KML file") }; if (Maps.tracks.isNotEmpty()) TextButton({ Maps.tracks.toList().forEach { Maps.dropTracks(it) } }) { Text("Clear files", color = Bad) } }
    Text("Detail", Modifier.padding(top = 10.dp, bottom = 6.dp), color = Dim); SingleChoiceSegmentedButtonRow(Modifier.fillMaxWidth()) { for ((i, d) in listOf(14 to "Normal", 15 to "Fine", 16 to "Finest").withIndex()) SegmentedButton(zoom == d.first, { zoom = d.first }, SegmentedButtonDefaults.itemShape(i, 3)) { Text(d.second) } }
    val big = tiles > MOST_TILES; Text(if (big) "Too large. Zoom the map in, or choose less detail." else "${size(tiles)} on the card, $tiles tiles.", Modifier.padding(vertical = 14.dp), color = if (big) Bad else Paper)
    Button({ Maps.make(name.trim().ifEmpty { "Map, ${"%.0f".format(km)} km wide" }, area, zoom, picked.map { Layer.valueOf(it) }.filter { !it.ontario || inside }.toSet()); done() }, Modifier.fillMaxWidth().height(50.dp), enabled = !big && Maps.work == null) { Text("Download") }
    if ("CROWN" in picked || "LOTS" in picked) Text("Crown land and lot lines are for orientation, not legal limits. Check access and hunting rules before you go.", Modifier.padding(top = 12.dp), color = Dim, fontSize = 13.sp)
}
