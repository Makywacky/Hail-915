package com.hail915.app

import android.content.Context
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

/** The same themes as on the Hail (core/look.h). */
class Theme(val name: String, val dark: Boolean, bg: Long, card: Long, card2: Long, ink: Long, dim: Long, hot: Long, onHot: Long, good: Long, bad: Long) {
    val bg = c(bg); val card = c(card); val card2 = c(card2); val ink = c(ink); val dim = c(dim); val hot = c(hot); val onHot = c(onHot); val good = c(good); val bad = c(bad)
    private fun c(v: Long) = Color(0xFF000000 or v)
}
val THEMES = listOf(
    Theme("Ember", true, 0x121514, 0x1F2423, 0x2D3432, 0xF2F4F1, 0xA3ADA8, 0xFF8348, 0x1E0D04, 0x5BD18B, 0xFF6B62),
    Theme("Midnight", true, 0x0B1220, 0x162136, 0x243250, 0xEAF0FF, 0x9FAECD, 0x5AA9FF, 0x04142B, 0x56D39A, 0xFF7A7A),
    Theme("Forest", true, 0x0E1911, 0x19281D, 0x283C2D, 0xEDF5EC, 0xA0B6A4, 0xB2DC55, 0x142004, 0x5BD18B, 0xFF8070),
    Theme("Red night", true, 0x000000, 0x1C0504, 0x340A08, 0xFF6A58, 0xD04838, 0xFF4030, 0x180000, 0xFF9060, 0xFF4030),
    Theme("Daylight", false, 0xF6F7F4, 0xE7EBE5, 0xD5DCD3, 0x17201B, 0x4F5A54, 0xC2480C, 0xFFFFFF, 0x137A40, 0xBE2A22),
    Theme("Paper", false, 0xF5EDDC, 0xE9DDC4, 0xDCCBAA, 0x2E2417, 0x66563F, 0xA2431A, 0xFFFFFF, 0x37703A, 0xAE231B),
    Theme("Clear dark", true, 0x000000, 0x1C1C1C, 0x383838, 0xFFFFFF, 0xE4E4E4, 0xFFD400, 0x000000, 0x6CFF9B, 0xFF9A9A),
    Theme("Clear light", false, 0xFFFFFF, 0xEAEAEA, 0xD2D2D2, 0x000000, 0x2C2C2C, 0x0038B0, 0xFFFFFF, 0x005C20, 0xA80000))

/** The theme of the app. Everything that reads a colour is drawn again when it changes. */
object Look {
    var theme by mutableStateOf(THEMES[0]); private set
    var name by mutableStateOf("Ember"); private set
    const val PHONE = "Like the phone"
    private fun prefs(c: Context) = c.getSharedPreferences("look", Context.MODE_PRIVATE)
    fun begin(c: Context, darkPhone: Boolean) { name = prefs(c).getString("theme", null)?.takeIf { n -> n == PHONE || THEMES.any { it.name == n } } ?: "Ember"; follow(darkPhone) }
    fun follow(darkPhone: Boolean) { theme = if (name == PHONE) THEMES.first { it.dark == darkPhone } else THEMES.first { it.name == name } }
    fun choose(c: Context, n: String, darkPhone: Boolean) { name = n; prefs(c).edit().putString("theme", n).apply(); follow(darkPhone) }
}
val Ink get() = Look.theme.bg; val Card get() = Look.theme.card; val Card2 get() = Look.theme.card2; val Paper get() = Look.theme.ink; val Dim get() = Look.theme.dim
val Hot get() = Look.theme.hot; val OnHot get() = Look.theme.onHot; val Good get() = Look.theme.good; val Bad get() = Look.theme.bad

@Composable fun Themed(content: @Composable () -> Unit) {
    val a = LocalContext.current as ComponentActivity; val phone = isSystemInDarkTheme(); LaunchedEffect(phone) { Look.follow(phone) }; val dark = Look.theme.dark
    LaunchedEffect(dark) { val s = if (dark) SystemBarStyle.dark(0) else SystemBarStyle.light(0, 0x66000000); a.enableEdgeToEdge(s, s) }
    val from = if (dark) darkColorScheme() else lightColorScheme()
    MaterialTheme(from.copy(primary = Hot, onPrimary = OnHot, background = Ink, onBackground = Paper, surface = Ink, onSurface = Paper, surfaceVariant = Card, onSurfaceVariant = Dim, surfaceContainer = Card, surfaceContainerHigh = Card, surfaceContainerHighest = Card2, surfaceContainerLow = Card, secondaryContainer = Card2, onSecondaryContainer = Paper, outline = Dim, outlineVariant = Card2, error = Bad), content = content)
}

@Composable fun ThemePicker() {
    val c = LocalContext.current; val phone = isSystemInDarkTheme(); Text("Look of this app", Modifier.padding(20.dp, 16.dp, 20.dp, 8.dp), color = Dim)
    Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp), Arrangement.spacedBy(8.dp)) { for (n in listOf(Look.PHONE) + THEMES.map { it.name }) {
        val t = if (n == Look.PHONE) THEMES.first { it.dark == phone } else THEMES.first { it.name == n }; val on = Look.name == n
        Column(Modifier.clip(RoundedCornerShape(16.dp)).clickable { Look.choose(c, n, phone) }.testTag("theme $n").padding(6.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Row(Modifier.border(if (on) 3.dp else 1.dp, if (on) Hot else Card2, RoundedCornerShape(14.dp)).clip(RoundedCornerShape(14.dp)).background(t.bg).size(92.dp, 56.dp).padding(10.dp), Arrangement.spacedBy(8.dp), Alignment.CenterVertically) {
                Box(Modifier.size(22.dp).clip(CircleShape).background(t.hot)); Column(verticalArrangement = Arrangement.spacedBy(5.dp)) { Box(Modifier.size(36.dp, 7.dp).clip(CircleShape).background(t.ink)); Box(Modifier.size(24.dp, 7.dp).clip(CircleShape).background(t.dim)) }
            }
            Text(n, Modifier.padding(top = 5.dp), color = if (on) Paper else Dim, fontSize = 12.sp)
        }
    } }
}
