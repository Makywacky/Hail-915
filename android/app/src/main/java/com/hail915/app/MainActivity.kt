package com.hail915.app

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.content.Intent
import android.content.pm.PackageManager
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.provider.Settings
import android.text.format.DateUtils
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.*
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterNotNull

val Ink = Color(0xFF121514); val Card = Color(0xFF1F2423); val Card2 = Color(0xFF2D3432); val Paper = Color(0xFFF2F4F1); val Dim = Color(0xFFA3ADA8); val Hot = Color(0xFFFF8348); val OnHot = Color(0xFF1E0D04); val Good = Color(0xFF5BD18B); val Bad = Color(0xFFFF6B62)
private val colors = darkColorScheme(primary = Hot, onPrimary = OnHot, background = Ink, onBackground = Paper, surface = Ink, onSurface = Paper, surfaceVariant = Card, onSurfaceVariant = Dim, surfaceContainer = Card, surfaceContainerHigh = Card, surfaceContainerHighest = Card2, secondaryContainer = Card2, onSecondaryContainer = Paper, outline = Dim, outlineVariant = Card2, error = Bad)

enum class Tab(val title: String) { CHATS("Chats"), MAP("Map"), FRIENDS("Friends"), HAIL("Hail") }

class MainActivity : ComponentActivity(), LocationListener {
    private var goTo by mutableIntStateOf(0)
    override fun onCreate(b: Bundle?) {
        super.onCreate(b); enableEdgeToEdge(SystemBarStyle.dark(0), SystemBarStyle.dark(0)); if (b == null) goTo = intent.getIntExtra("chat", 0)      // not again after the phone is turned
        if (BuildConfig.DEBUG) intent.getStringExtra("test")?.let { Hail.choose(it) }
        setContent { MaterialTheme(colorScheme = colors) { Surface(Modifier.fillMaxSize()) { Root(goTo, { goTo = 0 }, ::lend) } } }
    }
    override fun onNewIntent(i: Intent) { super.onNewIntent(i); i.getIntExtra("chat", 0).let { if (it != 0) goTo = it } }
    override fun onStart() { super.onStart(); Hail.visible = true; if (Hail.chosen != null) LinkService.start(this); lend() }
    override fun onStop() { super.onStop(); Hail.visible = false; getSystemService(LocationManager::class.java).removeUpdates(this) }
    /** Lends the phone's position to a Hail without GPS, only while the app is on screen. */
    @SuppressLint("MissingPermission") private fun lend() {
        val m = getSystemService(LocationManager::class.java); m.removeUpdates(this)
        if (Hail.lending && has(Manifest.permission.ACCESS_FINE_LOCATION) && LocationManager.GPS_PROVIDER in m.allProviders) m.requestLocationUpdates(LocationManager.GPS_PROVIDER, 5000, 0f, this)
    }
    override fun onLocationChanged(l: Location) = Hail.lend(Place(l.latitude, l.longitude), (l.speed * 3.6f).toInt())
    override fun onProviderDisabled(p: String) {}; override fun onProviderEnabled(p: String) {}
    @Deprecated("") override fun onStatusChanged(p: String?, s: Int, e: Bundle?) {}
    private fun has(p: String) = ContextCompat.checkSelfPermission(this, p) == PackageManager.PERMISSION_GRANTED
}

@Composable fun Root(goTo: Int, went: () -> Unit, lend: () -> Unit) {
    var tab by rememberSaveable { mutableStateOf(Tab.CHATS) }; var chat by rememberSaveable { mutableIntStateOf(0) }; val snack = remember { SnackbarHostState() }
    LaunchedEffect(goTo) { if (goTo == LinkService.FRIENDS_PAGE) { chat = 0; tab = Tab.FRIENDS; went() } else if (goTo != 0) { chat = goTo; went() } }
    // Clearing the line must not end the effect that shows it, so it is watched from inside. A newer line replaces an older one.
    LaunchedEffect(Unit) { snapshotFlow { Hail.problem }.filterNotNull().collectLatest { Hail.problem = null; snack.showSnackbar(it, duration = SnackbarDuration.Long) } }
    LaunchedEffect(Maps.said) { Maps.said?.let { Maps.said = null; Hail.problem = it } }
    if (Hail.chosen == null) { Scaffold(snackbarHost = { SnackbarHost(snack) }) { Setup(Modifier.padding(it)) }; return }
    val info = Hail.info
    if (Hail.connected && info != null && info.name.isEmpty()) NameDialog("What should others call you?", "", null) { Hail.name(it) }
    val c = Hail.find(chat); if (chat != 0 && c != null) { BackHandler { chat = 0 }; Chat(c, snack, { tab = Tab.MAP; chat = 0 }) { chat = 0 }; return }
    Scaffold(snackbarHost = { SnackbarHost(snack) }, bottomBar = {
        NavigationBar(containerColor = Card) { for (t in Tab.entries) NavigationBarItem(tab == t, { tab = t }, modifier = Modifier.testTag(t.name), label = { Text(t.title) }, colors = NavigationBarItemDefaults.colors(indicatorColor = Hot, selectedIconColor = OnHot, selectedTextColor = Paper), icon = {
            val n = when (t) { Tab.CHATS -> Hail.contacts.sumOf { it.unread }; Tab.FRIENDS -> Hail.contacts.count { it.state == Friendship.ASKS_ME }; else -> 0 }
            BadgedBox({ if (n > 0) Badge { Text("$n") } }) { Icon(when (t) { Tab.CHATS -> Icons.AutoMirrored.Filled.Send; Tab.MAP -> Icons.Filled.Place; Tab.FRIENDS -> Icons.Filled.Person; Tab.HAIL -> Icons.Filled.Settings }, null) }
        }) }
    }) { p -> Column(Modifier.padding(p).consumeWindowInsets(p).fillMaxSize()) {
        StatusBar(); Box(Modifier.weight(1f)) { when (tab) { Tab.CHATS -> Chats({ chat = it }) { tab = Tab.FRIENDS }; Tab.MAP -> MapPage { chat = it }; Tab.FRIENDS -> Friends { chat = it }; Tab.HAIL -> HailPage(lend) } }
    } }
}

/** The warning before the Hail goes to standby, on every page. */
@Composable private fun StandbyBar() {
    val at = Hail.standbyAt; if (at == 0L || !Hail.connected) return
    val left by produceState(((at - SystemClock.elapsedRealtime() + 999) / 1000).coerceAtLeast(0), at) { while (true) { value = ((at - SystemClock.elapsedRealtime() + 999) / 1000).coerceAtLeast(0); delay(250) } }
    Row(Modifier.fillMaxWidth().background(Card2).padding(16.dp, 10.dp, 10.dp, 10.dp).testTag("standby"), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) { Text(if (left > 0) "Disconnecting in $left s" else "Disconnecting now", fontWeight = FontWeight.SemiBold); Text("Your Hail is going to standby. Unsent text is saved.", color = Dim, fontSize = 13.sp) }
        Spacer(Modifier.width(10.dp)); Button({ Hail.stay() }) { Text("Stay connected") }
    }
}

@Composable private fun StatusBar() {
    if (Hail.connected) { StandbyBar(); return }
    if (Hail.asleep) { Text("Your Hail is in standby. Press its power button to reconnect.", Modifier.fillMaxWidth().background(Card2).padding(16.dp, 12.dp), fontSize = 14.sp); return }
    Row(Modifier.fillMaxWidth().background(Card2).padding(16.dp, 10.dp), verticalAlignment = Alignment.CenterVertically) {
        CircularProgressIndicator(Modifier.size(16.dp), Hot, 2.dp); Spacer(Modifier.width(12.dp))
        Text(when (Hail.status) { Status.PAIRING -> "Type the code your Hail shows"; Status.CONNECTING -> "Connecting"; else -> "Looking for your Hail. If it is asleep, press its power button." }, fontSize = 14.sp)
    }
}

// ---------------------------------------------------------------- finding a Hail
@Composable private fun Setup(m: Modifier) {
    val c = LocalContext.current; val need = if (Build.VERSION.SDK_INT >= 31) arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT) else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
    val ask = if (Build.VERSION.SDK_INT >= 33) need + Manifest.permission.POST_NOTIFICATIONS else need
    fun ok() = need.all { ContextCompat.checkSelfPermission(c, it) == PackageManager.PERMISSION_GRANTED }
    var looking by remember { mutableStateOf(false) }; var refused by remember { mutableStateOf(false) }; var found by remember { mutableStateOf<List<Found>>(emptyList()) }; var long by remember { mutableStateOf(false) }
    val finder = remember { Finder(c, { found = it }) { looking = false; Hail.problem = "Searching did not start. Turn Bluetooth off and on, then try again." } }
    fun go() { found = emptyList(); long = false; looking = finder.start(); if (!looking) Hail.problem = "Turn on Bluetooth first." }
    val enable = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { if (adapter(c)?.isEnabled == true) go() }
    fun next() { if (adapter(c) == null) Hail.problem = "This phone has no Bluetooth." else if (adapter(c)?.isEnabled == true) go() else enable.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)) }
    val permit = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { if (ok()) next() else refused = true }
    DisposableEffect(Unit) { onDispose { finder.stop() } }; LaunchedEffect(looking) { if (looking) { delay(12000); long = true } }
    Column(m.fillMaxSize().padding(24.dp)) {
        Spacer(Modifier.weight(.5f)); Text("Connect your Hail", fontSize = 30.sp, fontWeight = FontWeight.SemiBold); Spacer(Modifier.height(10.dp))
        Text("Switch it on and keep it close. It shows a six-digit code the first time.", color = Dim, fontSize = 16.sp); Spacer(Modifier.height(24.dp))
        if (!looking) { Button({ if (ok()) next() else permit.launch(ask) }, Modifier.fillMaxWidth().height(52.dp)) { Text("Find my Hail", fontSize = 16.sp) }
            if (refused) { Spacer(Modifier.height(16.dp)); Text("The app needs \"Nearby devices\" to find your Hail.", color = Bad); TextButton({ c.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, android.net.Uri.parse("package:" + c.packageName))) }) { Text("Open settings") } }
        } else {
            for (f in found) Row(Modifier.fillMaxWidth().padding(vertical = 5.dp).clip(RoundedCornerShape(14.dp)).background(Card).clickable { finder.stop(); Hail.choose(f.address) }.padding(16.dp), verticalAlignment = Alignment.CenterVertically) { Text(f.name, Modifier.weight(1f), fontSize = 17.sp, fontWeight = FontWeight.Medium); Text(if (f.rssi > -65) "Very close" else "Nearby", color = Dim) }
            Row(Modifier.padding(top = 14.dp), verticalAlignment = Alignment.CenterVertically) { CircularProgressIndicator(Modifier.size(18.dp), Hot, 2.dp); Spacer(Modifier.width(12.dp)); Text("Searching", color = Dim) }
            if (long && found.isEmpty()) Text("Nothing yet. Press the Hail's power button to wake it, and check that no other phone is connected to it.", Modifier.padding(top = 14.dp), color = Dim)
        }
        Spacer(Modifier.weight(1f))
    }
}

// ---------------------------------------------------------------- chats
@Composable private fun Title(s: String, extra: @Composable RowScope.() -> Unit = {}) = Row(Modifier.fillMaxWidth().padding(20.dp, 16.dp, 12.dp, 8.dp).heightIn(min = 40.dp), verticalAlignment = Alignment.CenterVertically) { Text(s, Modifier.weight(1f), fontSize = 28.sp, fontWeight = FontWeight.SemiBold); extra() }
@Composable private fun Empty(a: String, b: String, button: String? = null, on: () -> Unit = {}) = Column(Modifier.fillMaxSize().padding(40.dp), Arrangement.Center, Alignment.CenterHorizontally) { Text(a, fontSize = 18.sp, fontWeight = FontWeight.Medium, textAlign = TextAlign.Center); Spacer(Modifier.height(8.dp)); Text(b, color = Dim, textAlign = TextAlign.Center); if (button != null) { Spacer(Modifier.height(20.dp)); Button(on) { Text(button) } } }
@Composable fun Face(c: Contact, size: Int = 46) = Box(Modifier.size(size.dp).clip(CircleShape).background(faceColor(c.number)), Alignment.Center) { Text(initial(c.title), color = Ink, fontWeight = FontWeight.Bold, fontSize = (size * .42).sp) }
fun faceColor(n: Int) = listOf(0xFFFFB38A, 0xFF9FD8C0, 0xFFA9C7F5, 0xFFE8C46C, 0xFFD9B3E8, 0xFFB9D67A).let { Color(it[n % it.size]) }
fun ago(s: Long) = when { s < 60 -> "just now"; s < 3600 -> "${s / 60} min ago"; s < 86400 -> "${s / 3600} h ago"; else -> "${s / 86400} d ago" }
fun state(c: Contact) = when { c.state == Friendship.ASKED -> "Waiting for them to accept"; c.state == Friendship.ASKS_ME -> "Wants to be friends"; c.calling -> "Waking their Hail"; c.asleep -> "On standby"; c.heardAgo == null -> "Not heard yet"; else -> "Heard ${ago(c.heardAgo)}" + over(c) }
fun over(c: Contact) = when (c.hops) { 0 -> ""; 1 -> ", through 1 Hail"; 2 -> ", through 2 Hails"; else -> ", through 3 or more Hails" }

@Composable private fun Chats(open: (Int) -> Unit, friends: () -> Unit) {
    val last = remember(Hail.texts, Hail.me) { Hail.store.last(Hail.me) }; val list = Hail.contacts.filter { it.state == Friendship.FRIENDS }.sortedByDescending { last[it.number]?.id ?: 0 }
    Column { Title("Chats"); if (list.isEmpty()) Empty("No friends yet", "Add someone by their Hail number to text them.", "Add a friend", friends) else LazyColumn { items(list, { it.number }) { c ->
        val t = last[c.number]; Row(Modifier.fillMaxWidth().clickable { open(c.number) }.padding(20.dp, 11.dp).testTag("chat ${c.title}"), verticalAlignment = Alignment.CenterVertically) {
            Face(c); Column(Modifier.weight(1f).padding(horizontal = 14.dp)) { Text(c.title, fontSize = 17.sp, fontWeight = FontWeight.Medium, maxLines = 1, overflow = TextOverflow.Ellipsis); Text(t?.let { (if (it.state == Sent.INCOMING) "" else "You: ") + it.text } ?: state(c), color = if (c.unread > 0) Paper else Dim, maxLines = 1, overflow = TextOverflow.Ellipsis) }
            Column(horizontalAlignment = Alignment.End) { if (t != null) Text(time(t.at), color = Dim, fontSize = 13.sp); if (c.unread > 0) Badge(Modifier.padding(top = 4.dp), containerColor = Hot, contentColor = OnHot) { Text("${c.unread}") } }
        } } } }
}
@Composable private fun time(at: Long): String { val c = LocalContext.current; return DateUtils.formatDateTime(c, at, if (DateUtils.isToday(at)) DateUtils.FORMAT_SHOW_TIME else DateUtils.FORMAT_SHOW_DATE or DateUtils.FORMAT_ABBREV_MONTH) }

private val QUICK = listOf("OK", "Yes", "No", "On my way", "Where are you?", "Wait for me", "I made it", "Heading back", "I need help")
@OptIn(ExperimentalMaterial3Api::class)
@Composable private fun Chat(c: Contact, snack: SnackbarHostState, toMap: () -> Unit, back: () -> Unit) {
    val x = LocalContext.current; val all = remember(Hail.texts, c.number) { Hail.store.chat(Hail.me, c.number).asReversed() }; val draft = Hail.draft(c.number); var more by remember { mutableStateOf(false) }; val list = rememberLazyListState()
    DisposableEffect(c.number) { Hail.openChat = c.number; Hail.read(c.number); LinkService.clear(x, c.number); onDispose { Hail.openChat = null } }
    val life = androidx.lifecycle.compose.LocalLifecycleOwner.current
    DisposableEffect(life, c.number) { val o = androidx.lifecycle.LifecycleEventObserver { _, e -> if (e == androidx.lifecycle.Lifecycle.Event.ON_STOP) Hail.openChat = null; if (e == androidx.lifecycle.Lifecycle.Event.ON_START) { Hail.openChat = c.number; Hail.read(c.number); LinkService.clear(x, c.number) } }; life.lifecycle.addObserver(o); onDispose { life.lifecycle.removeObserver(o) } }
    LaunchedEffect(all.firstOrNull()?.id) { list.animateScrollToItem(0) }
    fun send() { val s = draft.trim(); if (s.isNotEmpty() && bytesOf(s) <= TEXT_MAX && Hail.text(c.number, s)) Hail.draft(c.number, "") }
    Scaffold(snackbarHost = { SnackbarHost(snack) }, topBar = { Column { TopAppBar({ Column { Text(c.title, fontSize = 19.sp, fontWeight = FontWeight.SemiBold, maxLines = 1, overflow = TextOverflow.Ellipsis); Text(where(c) ?: state(c), color = Dim, fontSize = 13.sp, maxLines = 1) } }, navigationIcon = { IconButton(back) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "Back") } },
        actions = { IconButton({ more = true }) { Icon(Icons.Filled.MoreVert, "More") } }, colors = TopAppBarDefaults.topAppBarColors(containerColor = Card)); StandbyBar() } },
        bottomBar = { Column(Modifier.background(Card).navigationBarsPadding().imePadding()) {
            if (!Hail.connected) Text(if (Hail.asleep) "Your Hail is in standby. Press its power button to reconnect." else "Your Hail is not connected", Modifier.padding(20.dp, 8.dp, 20.dp, 0.dp), color = Dim, fontSize = 13.sp); val left = TEXT_MAX - bytesOf(draft)
            // the same ready-made texts as on the Hail. The last one also shares your location for an hour
            if (draft.isEmpty() && Hail.connected && c.state == Friendship.FRIENDS) LazyRow(Modifier.fillMaxWidth().padding(top = 8.dp), contentPadding = PaddingValues(horizontal = 12.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) { items(QUICK) { q -> FilledTonalButton({ if (Hail.text(c.number, q) && q == QUICK.last() && !c.sharing) Hail.share(c.number, 3600) }, contentPadding = PaddingValues(16.dp, 0.dp)) { if (q == QUICK.last()) Text("$q + my location", color = Bad) else Text(q, color = Paper) } } }
            Row(Modifier.padding(12.dp, 8.dp), verticalAlignment = Alignment.CenterVertically) {
                TextField(draft, { Hail.draft(c.number, it); Hail.typing() }, Modifier.weight(1f).testTag("draft"), placeholder = { Text("Text") }, maxLines = 5, shape = RoundedCornerShape(24.dp), keyboardOptions = KeyboardOptions(KeyboardCapitalization.Sentences), colors = TextFieldDefaults.colors(focusedContainerColor = Card2, unfocusedContainerColor = Card2, focusedIndicatorColor = Color.Transparent, unfocusedIndicatorColor = Color.Transparent), suffix = if (left < 40) { { Text("$left", color = if (left < 0) Bad else Dim, fontSize = 13.sp) } } else null)
                Spacer(Modifier.width(8.dp)); FilledIconButton(::send, Modifier.size(48.dp), draft.isNotBlank() && left >= 0 && Hail.connected) { Icon(Icons.AutoMirrored.Filled.Send, "Send") }
            } } }) { p ->
        if (all.isEmpty()) Box(Modifier.padding(p)) { Empty("No texts yet", "Say something to ${c.title}.") }
        LazyColumn(Modifier.padding(p).consumeWindowInsets(p).fillMaxSize(), list, reverseLayout = true, contentPadding = PaddingValues(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp, Alignment.Bottom)) { items(all, { it.id }) { t ->
            val mine = t.state != Sent.INCOMING; Column(Modifier.fillMaxWidth(), horizontalAlignment = if (mine) Alignment.End else Alignment.Start) {
                Text(t.text, Modifier.widthIn(max = 300.dp).clip(RoundedCornerShape(18.dp)).background(if (mine) Hot else Card).padding(14.dp, 9.dp), color = if (mine) OnHot else Paper, fontSize = 16.sp)
                placeIn(t.text)?.let { TextButton({ Hail.pin = it; toMap() }) { Text("Show on the map", color = Hot) } }
                Text(time(t.at) + when (t.state) { Sent.INCOMING -> ""; Sent.WAITING -> ", waiting"; Sent.DELIVERED -> ", delivered" }, Modifier.padding(8.dp, 2.dp, 8.dp, 6.dp), color = Dim, fontSize = 12.sp)
            } } }
    }
    if (more) FriendSheet(c, { more = false }, back)
}

/** Distance and direction, when both positions are known. */
fun where(c: Contact): String? { val p = c.place ?: return null; if (!c.live) return null; val m = Hail.info?.place ?: return "Live"; val r = FloatArray(2); Location.distanceBetween(m.lat, m.lon, p.lat, p.lon, r); val d = if (r[0] < 1000) "${r[0].toInt()} m" else "%.1f km".format(r[0] / 1000); return "Live, $d ${listOf("N", "NE", "E", "SE", "S", "SW", "W", "NW")[Math.floorMod(Math.round(r[1] / 45), 8)]}" + over(c) }

@OptIn(ExperimentalMaterial3Api::class)
@Composable private fun FriendSheet(c: Contact, close: () -> Unit, gone: () -> Unit) {
    var renaming by remember { mutableStateOf(false) }; var sure by remember { mutableStateOf(false) }
    ModalBottomSheet(close, containerColor = Card) { Column(Modifier.padding(20.dp, 0.dp, 20.dp, 28.dp)) {
        Text(c.title, fontSize = 22.sp, fontWeight = FontWeight.SemiBold); Text(pretty(c.number) + (if (c.heardAgo != null) ", ${state(c).lowercase()}, ${c.rssi} dBm" else ""), color = Dim); Spacer(Modifier.height(16.dp))
        if (c.sharing) OutlinedButton({ Hail.stop(c.number); close() }, Modifier.fillMaxWidth()) { Text("Stop sharing my location" + if (c.shareMinutes > 0) " (${c.shareMinutes} min left)" else "") }
        else { Text("Share my location", color = Dim, fontSize = 14.sp); Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) { for ((s, t) in listOf("1 hour" to 3600, "8 hours" to 28800, "Always" to 0)) FilledTonalButton({ Hail.share(c.number, t); close() }, Modifier.weight(1f), contentPadding = PaddingValues(4.dp)) { Text(s) } } }
        Spacer(Modifier.height(12.dp)); OutlinedButton({ renaming = true }, Modifier.fillMaxWidth()) { Text("Change name") }
        TextButton({ if (sure) { if (Hail.remove(c.number)) gone(); close() } else sure = true }, Modifier.fillMaxWidth()) { Text(if (sure) "Tap again to remove ${c.title} and your texts" else "Remove friend", color = Bad) }
    } }
    if (renaming) NameDialog("Name for ${pretty(c.number)}", c.name, { renaming = false }) { Hail.rename(c.number, it); renaming = false; close() }
}
@Composable private fun NameDialog(title: String, was: String, cancel: (() -> Unit)?, done: (String) -> Unit) {
    var s by rememberSaveable { mutableStateOf(was) }
    AlertDialog({ cancel?.invoke() }, { TextButton({ done(s.trim()) }, enabled = s.isNotBlank()) { Text("Save") } }, dismissButton = cancel?.let { { TextButton(it) { Text("Cancel") } } }, title = { Text(title, fontSize = 20.sp) }, containerColor = Card,
        text = { OutlinedTextField(s, { s = fit(it, NAME_MAX) }, Modifier.testTag("name"), singleLine = true, keyboardOptions = KeyboardOptions(KeyboardCapitalization.Words)) })
}

// ---------------------------------------------------------------- friends
@Composable private fun Friends(open: (Int) -> Unit) {
    var adding by rememberSaveable { mutableStateOf(false) }; var sheet by remember { mutableIntStateOf(0) }; val known = Hail.contacts.map { it.number }.toSet(); val near = Hail.nearby.filter { it.number !in known }
    Column { Title("Friends") { Button({ adding = true }) { Icon(Icons.Filled.Add, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Add") } }
        LazyColumn(Modifier.weight(1f)) {
            items(Hail.contacts.sortedBy { if (it.state == Friendship.ASKS_ME) 0 else 1 }, { it.number }) { c -> Row(Modifier.fillMaxWidth().clickable { if (c.state == Friendship.FRIENDS) open(c.number) else sheet = c.number }.padding(20.dp, 10.dp), verticalAlignment = Alignment.CenterVertically) {
                Face(c); Column(Modifier.weight(1f).padding(horizontal = 14.dp)) { Text(c.title, fontSize = 17.sp, fontWeight = FontWeight.Medium); Text(if (c.state == Friendship.ASKS_ME) pretty(c.number) else state(c), color = Dim, fontSize = 14.sp) }
                if (c.state == Friendship.ASKS_ME) { TextButton({ Hail.remove(c.number) }) { Text("Decline", color = Dim) }; Button({ Hail.accept(c.number) }) { Text("Accept") } }
            } }
            item { Row(Modifier.padding(20.dp, 22.dp, 12.dp, 4.dp), verticalAlignment = Alignment.CenterVertically) { Text("In radio range", Modifier.weight(1f), color = Dim); TextButton({ Hail.look() }) { Text("Look again") } } }
            if (near.isEmpty()) item { Text("Nobody new heard yet. Others show up here when they are visible.", Modifier.padding(20.dp, 4.dp), color = Dim) }
            items(near, { "n${it.number}" }) { n -> Row(Modifier.fillMaxWidth().padding(20.dp, 8.dp), verticalAlignment = Alignment.CenterVertically) { Column(Modifier.weight(1f)) { Text(n.name, fontSize = 17.sp); Text(pretty(n.number), color = Dim, fontSize = 14.sp) }; OutlinedButton({ Hail.add(n.number, "") }) { Text("Ask") } } }
        }
    }
    if (adding) AddDialog { adding = false }
    Hail.find(sheet)?.let { FriendSheet(it, { sheet = 0 }) {} }
}
@Composable private fun AddDialog(close: () -> Unit) {
    var number by rememberSaveable { mutableStateOf("") }; var name by rememberSaveable { mutableStateOf("") }; val n = parseNumber(number)
    AlertDialog(close, { TextButton({ if (Hail.add(n!!, name.trim())) close() }, enabled = n != null && n != Hail.me) { Text("Ask") } }, dismissButton = { TextButton(close) { Text("Cancel") } }, title = { Text("Add a friend") }, containerColor = Card, text = { Column {
        Text("Their number is on the Me page of their Hail. They get a request.", color = Dim); Spacer(Modifier.height(14.dp))
        OutlinedTextField(number, { s -> number = s.filter { it.isDigit() || it == '-' || it == ' ' }.take(9) }, Modifier.testTag("number"), label = { Text("Number, 7 digits") }, singleLine = true, keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Phone, imeAction = ImeAction.Next), isError = n == Hail.me && n != null)
        OutlinedTextField(name, { name = fit(it, NAME_MAX) }, label = { Text("Name (optional)") }, singleLine = true)
    } })
}

// ---------------------------------------------------------------- the Hail itself
@Composable private fun HailPage(lend: () -> Unit) {
    val i = Hail.info; val c = LocalContext.current; var naming by remember { mutableStateOf(false) }; var sure by remember { mutableStateOf(false) }; var lending by remember { mutableStateOf(Hail.lending) }
    val permit = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { ok -> lending = ok; Hail.lending = ok; lend(); if (!ok) Hail.problem = "Allow precise location to lend this phone's position." }
    Column(Modifier.verticalScroll(rememberScrollState()).padding(bottom = 24.dp)) {
        Title("Hail"); if (i != null) Column(Modifier.padding(horizontal = 20.dp)) {
            Text("Your number", color = Dim); Text(pretty(i.number), fontSize = 38.sp, fontWeight = FontWeight.SemiBold); Row(verticalAlignment = Alignment.CenterVertically) { Text(i.name.ifEmpty { "No name yet" }, Modifier.weight(1f), fontSize = 18.sp); TextButton({ naming = true }, enabled = Hail.connected) { Text("Change name") } }
            if (i.clash) Text("Another Hail in range uses this number. Agree on who changes it.", Modifier.padding(vertical = 8.dp), color = Bad); Spacer(Modifier.height(8.dp))
            Line("Battery", if (!Hail.connected) "Last seen at ${i.battery}%" else "${i.battery}%" + if (i.charging) ", charging" else "", if (i.battery < 15) Bad else Paper)
            Line("Radio", if (i.radioOk) "Working" else "Not found", if (i.radioOk) Good else Bad); Line("Position", if (i.place != null) (if (i.satellites > 0) "GPS, ${i.satellites} satellites" else "Known") else "Searching", if (i.place != null) Good else Paper); Line("Map card", if (i.cardOk) "Found" else "None", Paper); Line("Software", i.version, Paper)
            Toggle("Visible to people nearby", "Your name and number show up on other Hails", i.visible, Hail.connected) { Hail.visible(it) }
            Toggle("Pass on for others", "Your Hail carries texts and positions for Hails that can't reach each other", i.relay > 0, Hail.connected) { Hail.relay(if (it) 1 else 0) }
            Toggle("Always awake for others", "No standby, so the battery lasts much shorter", i.relay == 2, Hail.connected && i.relay > 0) { Hail.relay(if (it) 2 else 1) }
            Toggle("Use this phone's location", "For a Hail without GPS, while this app is open", lending, true) { v -> if (v && ContextCompat.checkSelfPermission(c, Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED) permit.launch(Manifest.permission.ACCESS_FINE_LOCATION) else { lending = v; Hail.lending = v; lend() } }
        }
        TextButton({ if (sure) Hail.forget() else sure = true }, Modifier.padding(horizontal = 8.dp)) { Text(if (sure) "Tap again to disconnect" else "Use another Hail", color = if (sure) Bad else Hot) }
        Text("From software 13 on, texts and positions are encrypted between friends. Compare the six-digit code on both Hails: open the friend there.", Modifier.padding(20.dp, 8.dp), color = Dim, fontSize = 13.sp)
    }
    if (naming && i != null) NameDialog("What should others call you?", i.name, { naming = false }) { Hail.name(it); naming = false }
}
@Composable private fun Line(a: String, b: String, c: Color) { Row(Modifier.fillMaxWidth().padding(vertical = 12.dp)) { Text(a, Modifier.weight(1f), color = Dim); Text(b, color = c) }; HorizontalDivider(color = Card2) }
@Composable private fun Toggle(a: String, b: String, on: Boolean, can: Boolean, set: (Boolean) -> Unit) = Row(Modifier.fillMaxWidth().padding(vertical = 12.dp), verticalAlignment = Alignment.CenterVertically) { Column(Modifier.weight(1f).padding(end = 12.dp)) { Text(a); Text(b, color = Dim, fontSize = 13.sp) }; Switch(on, set, enabled = can) }
