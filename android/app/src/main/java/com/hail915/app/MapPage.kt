package com.hail915.app

import android.content.Context
import android.graphics.*
import android.graphics.drawable.BitmapDrawable
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.LocationOn
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import org.osmdroid.config.Configuration
import org.osmdroid.tileprovider.tilesource.TileSourceFactory
import org.osmdroid.util.BoundingBox
import org.osmdroid.util.GeoPoint
import org.osmdroid.views.CustomZoomButtonsController
import org.osmdroid.views.MapView
import org.osmdroid.events.MapEventsReceiver
import org.osmdroid.views.overlay.MapEventsOverlay
import org.osmdroid.views.overlay.Marker
import java.io.File

private fun pin(c: Context, letter: String, color: Int, old: Boolean): BitmapDrawable {
    val d = c.resources.displayMetrics.density; val s = (44 * d).toInt(); val b = Bitmap.createBitmap(s, s, Bitmap.Config.ARGB_8888); val g = Canvas(b); val p = Paint(Paint.ANTI_ALIAS_FLAG); val m = s / 2f
    p.color = 0xFF121514.toInt(); g.drawCircle(m, m, 20 * d, p); p.color = color; if (old) p.alpha = 150; g.drawCircle(m, m, 17 * d, p); p.color = 0xFF121514.toInt(); p.textSize = 17 * d; p.typeface = Typeface.DEFAULT_BOLD; p.textAlign = Paint.Align.CENTER; g.drawText(letter, m, m + 6 * d, p); return BitmapDrawable(c.resources, b)
}

@Composable fun MapPage(open: (Int) -> Unit) {
    val c = LocalContext.current; val me = Hail.info?.place; val friends = Hail.contacts.filter { it.place != null }; var picked by remember { mutableIntStateOf(0) }; var placed by remember { mutableStateOf(false) }
    val map = remember {
        Configuration.getInstance().apply { userAgentValue = "Hail915/${BuildConfig.VERSION_NAME} (${c.packageName})"; osmdroidBasePath = File(c.filesDir, "map"); osmdroidTileCache = File(c.filesDir, "map/tiles"); tileFileSystemCacheMaxBytes = 500L shl 20; tileFileSystemCacheTrimBytes = 400L shl 20; expirationOverrideDuration = 90L * 86400000 }
        MapView(c).apply { setTileSource(TileSourceFactory.MAPNIK); setMultiTouchControls(true); zoomController.setVisibility(CustomZoomButtonsController.Visibility.NEVER); isTilesScaledToDpi = true; minZoomLevel = 3.0; controller.setZoom(12.0); controller.setCenter(GeoPoint(43.6532, -79.3832)) }
    }
    fun points() = (friends.mapNotNull { it.place } + listOfNotNull(me)).map { GeoPoint(it.lat, it.lon) }
    fun fitAll() { val p = points(); if (p.size == 1) { map.controller.setCenter(p[0]); map.controller.setZoom(15.0) } else if (p.size > 1) map.post { if (map.width > 0) map.zoomToBoundingBox(BoundingBox.fromGeoPoints(p).increaseByScale(1.5f), false, 100, 17.0, null) } }
    var maps by remember { mutableStateOf(false) }; var area by remember { mutableStateOf(Area(43.6, -79.5, 43.7, -79.3)) }
    DisposableEffect(Unit) { map.onResume(); onDispose { map.onPause(); map.onDetach() } }
    val pinned = Hail.pin; LaunchedEffect(Unit) { Hail.pin?.let { placed = true; map.controller.setCenter(GeoPoint(it.lat, it.lon)); map.controller.setZoom(15.0) } }
    LaunchedEffect(me != null, friends.size) { if (!placed && points().isNotEmpty()) { placed = true; fitAll() } }
    Box(Modifier.fillMaxSize().clipToBounds()) {
        AndroidView({ map }, Modifier.fillMaxSize(), update = { m ->
            m.overlays.clear(); m.overlays.add(MapEventsOverlay(object : MapEventsReceiver { override fun singleTapConfirmedHelper(p: GeoPoint) = false; override fun longPressHelper(p: GeoPoint): Boolean { picked = 0; Hail.pin = Place(p.latitude, p.longitude); return true } })); fun mark(p: Place, icon: BitmapDrawable, tap: () -> Unit) = m.overlays.add(Marker(m).apply { position = GeoPoint(p.lat, p.lon); this.icon = icon; setAnchor(.5f, .5f); setInfoWindow(null); setOnMarkerClickListener { _, _ -> tap(); true } })
            for (f in friends) mark(f.place!!, pin(c, initial(f.title), faceColor(f.number).toArgb(), !f.live)) { picked = f.number }; if (me != null) mark(me, pin(c, "Me", Hot.toArgb(), false)) { picked = 0 }; if (pinned != null) mark(pinned, pin(c, "★", 0xFFFFD24A.toInt(), false)) { picked = 0 }; m.invalidate()
        })
        Text("© OpenStreetMap contributors", Modifier.align(Alignment.BottomStart).background(Ink.copy(alpha = .7f)).padding(6.dp, 3.dp), fontSize = 11.sp)
        Column(Modifier.align(Alignment.TopEnd).padding(14.dp), Arrangement.spacedBy(10.dp)) {
            SmallFloatingActionButton({ if (me != null) { map.controller.animateTo(GeoPoint(me.lat, me.lon), 16.0, 500L) } else Hail.problem = "Your Hail has no position yet." }, containerColor = Card, contentColor = Paper) { Icon(Icons.Filled.Home, "Show me") }
            SmallFloatingActionButton({ if (friends.isEmpty()) Hail.problem = "No friend shares their location with you now." else fitAll() }, containerColor = Card, contentColor = Paper) { Icon(Icons.Filled.LocationOn, "Show everyone") }
        }
        ExtendedFloatingActionButton({ map.boundingBox.let { area = Area(it.latSouth, it.lonWest, it.latNorth, it.lonEast) }; maps = true }, Modifier.align(Alignment.TopStart).padding(14.dp).height(44.dp).testTag("maps"), containerColor = Card, contentColor = Paper) { Text(Maps.work?.title ?: "Maps for the Hail") }
        friends.firstOrNull { it.number == picked }?.let { f -> Row(Modifier.align(Alignment.BottomCenter).padding(14.dp, 14.dp, 14.dp, 34.dp).fillMaxWidth().clip(RoundedCornerShape(18.dp)).background(Card).clickable { open(f.number) }.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
            Face(f); Column(Modifier.weight(1f).padding(horizontal = 14.dp)) { Text(f.title, fontSize = 17.sp, fontWeight = FontWeight.Medium); Text(listOfNotNull(where(f) ?: "Last seen here", ago(f.placeAgo), if (f.kmh > 2) "${f.kmh} km/h" else null, if (f.battery > 0) "battery ${f.battery}%" else null).joinToString(", "), color = Dim, fontSize = 13.sp) }; Text("Chat", color = Hot, fontWeight = FontWeight.Medium)
        } }
        if (pinned != null && friends.none { it.number == picked }) Column(Modifier.align(Alignment.BottomCenter).padding(14.dp, 14.dp, 14.dp, 34.dp).fillMaxWidth().clip(RoundedCornerShape(18.dp)).background(Card).padding(14.dp).testTag("pin")) {
            Row(verticalAlignment = Alignment.CenterVertically) { Column(Modifier.weight(1f)) { Text("Pin", fontSize = 17.sp, fontWeight = FontWeight.Medium); Text("%.5f, %.5f".format(java.util.Locale.ROOT, pinned.lat, pinned.lon), color = Dim, fontSize = 13.sp) }; TextButton({ Hail.pin = null }) { Text("Clear", color = Hot) } }
            val to = Hail.contacts.filter { it.state == Friendship.FRIENDS }; if (to.isNotEmpty() && Hail.connected) LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) { items(to, { it.number }) { f -> FilledTonalButton({ if (Hail.text(f.number, meetHere(pinned))) open(f.number) }) { Text("Send to ${f.title}") } } }
        }
        if (maps) MapsPage(area) { maps = false }
    }
}
