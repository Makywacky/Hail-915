package com.hail915.app

import android.Manifest
import android.content.Intent
import android.graphics.Bitmap
import androidx.compose.ui.test.*
import androidx.compose.ui.test.junit4.createEmptyComposeRule
import androidx.test.core.app.ActivityScenario
import androidx.test.core.app.ApplicationProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.Until
import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Uses the app the way a person does, against the simulated Hail on the computer that runs the emulator. */
@OptIn(ExperimentalTestApi::class)
@RunWith(AndroidJUnit4::class)
class WholeTest {
    @get:Rule val ui = createEmptyComposeRule()
    private val inst = InstrumentationRegistry.getInstrumentation(); private val device = UiDevice.getInstance(inst); private var n = 0
    private fun shot(name: String) { Thread.sleep(900); val f = File(inst.targetContext.getExternalFilesDir(null), "%02d-%s.png".format(++n, name)); inst.uiAutomation.takeScreenshot()?.let { b -> f.outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } } }
    private fun see(s: String, ms: Long = 20000) = ui.waitUntilAtLeastOneExists(hasText(s, substring = true), ms)
    @Test fun everything() {
        ActivityScenario.launch(MainActivity::class.java).use { see("Find my Hail"); shot("setup") }
        for (p in listOf(Manifest.permission.POST_NOTIFICATIONS, Manifest.permission.BLUETOOTH_CONNECT, Manifest.permission.BLUETOOTH_SCAN)) runCatching { inst.uiAutomation.grantRuntimePermission(inst.targetContext.packageName, p) }
        val i = Intent(ApplicationProvider.getApplicationContext(), MainActivity::class.java).putExtra("test", "tcp:10.0.2.2:9150")
        ActivityScenario.launch<MainActivity>(i).use {
            see("Alex"); see("Meet at the pier at 5?"); shot("chats")
            ui.onNodeWithTag("chat Alex").performClick(); see("I see you on the map"); shot("chat")
            ui.onNodeWithTag("draft").performTextInput("On my way, 10 minutes"); ui.onNodeWithContentDescription("Send").performClick(); see("On my way, 10 minutes"); see("Copy: On my way", 30000); see("delivered"); shot("answered")
            ui.onNodeWithText("OK").performClick(); see("Copy: OK", 30000)
            ui.onNodeWithTag("draft").performTextInput("x".repeat(161)); ui.onNodeWithContentDescription("Send").assertIsNotEnabled(); ui.onNodeWithTag("draft").performTextClearance()
            ui.onNodeWithContentDescription("More").performClick(); see("8 hours"); shot("friend"); ui.onNodeWithText("8 hours").performClick()
            ui.waitUntil(15000) { Hail.contacts.any { it.name == "Alex" && it.sharing } }
            ui.onNodeWithContentDescription("Back").performClick()
            // what the app has to say stays readable for a while
            inst.runOnMainSync { Hail.problem = "This line stays" }; see("This line stays"); Thread.sleep(2500); shot("message"); ui.onNodeWithText("This line stays").assertExists()
            ui.onNodeWithTag("FRIENDS").performClick(); see("Accept"); shot("friends"); ui.onNodeWithText("Accept").performClick(); ui.waitUntil(20000) { Hail.contacts.any { it.name == "Sam" && it.state == Friendship.FRIENDS } }
            ui.onAllNodesWithText("Ask").onFirst().performClick(); ui.waitUntil(20000) { Hail.contacts.any { it.name == "Kim" && it.state == Friendship.FRIENDS } }; shot("all-friends")
            ui.onNodeWithTag("MAP").performClick(); Thread.sleep(9000); shot("map")
            inst.runOnMainSync { Hail.pin = Place(43.62, -79.51) }; see("Send to Alex"); shot("map-pin"); ui.onNodeWithText("Send to Alex").performClick(); see("Copy: Meet here: 43.62000, -79.51000", 30000); ui.onAllNodesWithText("Show on the map").onFirst().performClick(); ui.onNodeWithTag("pin").assertExists(); ui.onNodeWithText("Clear").performClick(); assertNull(Hail.pin)
            ui.onNodeWithTag("HAIL").performClick(); see("Your number"); shot("hail"); ui.onNodeWithText("Use another Hail").performScrollTo(); ui.onNodeWithTag("theme Daylight").performScrollTo().performClick(); ui.waitUntil(5000) { !Look.theme.dark }; shot("theme-daylight"); ui.onNodeWithTag("theme Ember").performScrollTo().performClick(); ui.waitUntil(5000) { Look.theme.dark }; ui.onNodeWithText("Always awake for others").performScrollTo(); shot("hail-relay"); inst.runOnMainSync { Hail.relay(2) }; ui.waitUntil(8000) { Hail.info?.relay == 2 }; inst.runOnMainSync { Hail.relay(1) }; ui.waitUntil(8000) { Hail.info?.relay == 1 }; ui.onNodeWithText("Change name").performScrollTo(); ui.onNodeWithText("Change name").performClick(); ui.onNodeWithTag("name").performTextReplacement("Max W"); ui.onNodeWithText("Save").performClick(); ui.waitUntil(10000) { Hail.info?.name == "Max W" }
            // a text that arrives while the app is not on screen
            inst.runOnMainSync { Hail.text(Hail.contacts.first { it.name == "Alex" }.number, "Are you there?") }; device.pressHome(); device.openNotification()
            assertTrue("notification", device.wait(Until.hasObject(By.textContains("Copy: Are you there?")), 30000)); shot("notification"); inst.runOnMainSync { LinkService.asks(inst.targetContext, Hail.contacts.first().copy(number = 1234567, name = "Robin", state = Friendship.ASKS_ME)) }
            assertTrue("request", device.wait(Until.hasObject(By.textContains("Robin wants to be friends")), 10000)); inst.runOnMainSync { LinkService.clear(inst.targetContext, 1234567) }; device.pressBack(); device.pressHome()
        }
        // the connection comes back by itself, and nothing is stored twice
        val before = Hail.store.chat(Hail.me, Hail.contacts.first { it.name == "Alex" }.number).size; inst.runOnMainSync { Hail.choose("tcp:10.0.2.2:9150") }; Thread.sleep(500); ui.waitUntil(20000) { Hail.connected }; Thread.sleep(3000)
        assertEquals(before, Hail.store.chat(Hail.me, Hail.contacts.first { it.name == "Alex" }.number).size)
        // a map: the page, then one drawn here and sent to the simulated Hail, which cuts the connection once after 20 tiles
        ActivityScenario.launch<MainActivity>(Intent(ApplicationProvider.getApplicationContext(), MainActivity::class.java)).use {
            see("Alex"); ui.onNodeWithTag("MAP").performClick(); ui.onNodeWithTag("maps").performClick(); ui.onNodeWithText("Get a map of what's on screen").performClick(); see("Roads, trails and water"); shot("map-new"); ui.onNodeWithContentDescription("Back").performClick()
            val a = Area(43.60, -79.55, 43.66, -79.45); val road = Shape("primary", "Lake Shore", listOf(intArrayOf(worldX(-79.55), worldY(43.60), worldX(-79.45), worldY(43.66)))); val lake = Shape("water", "Lake Ontario", listOf(intArrayOf(worldX(-79.55), worldY(43.60), worldX(-79.45), worldY(43.60), worldX(-79.45), worldY(43.62))), true)
            val m = Maps.render("test", "Lakeshore", a, 15, setOf(Layer.BASE), listOf(road, lake)); assertTrue(m.tiles > 100); assertEquals(a.tiles(FIRST_ZOOM..15).toInt(), m.tiles)
            inst.runOnMainSync { Maps.send(m) }; ui.waitUntil(60000) { Maps.work == null }; ui.waitUntil(5000) { Maps.list.any { it.id == "test" && it.done } }; see("On your Hail"); shot("map-sent")
            // made again: the Hail still has the older tiles, so it can still be taken off there
            Maps.render("test", "Lakeshore", a, 15, setOf(Layer.BASE), listOf(road, lake), true); see("Updated here"); assertTrue(Maps.list.first { it.id == "test" }.onHail)
            inst.runOnMainSync { Maps.send(Maps.list.first { it.id == "test" }, true) }; ui.waitUntil(60000) { Maps.work == null && Maps.list.none { it.id == "test" } }
        }
        // standby: a warning, a way to call it off, and a half-typed text that survives
        val alex = Hail.contacts.first { it.name == "Alex" }.number; inst.runOnMainSync { Hail.stop(alex) }
        ActivityScenario.launch<MainActivity>(Intent(ApplicationProvider.getApplicationContext(), MainActivity::class.java)).use {
            see("Alex"); ui.onNodeWithTag("chat Alex").performClick(); ui.onNodeWithTag("draft").performTextInput("Half a tex")
            see("Disconnecting in", 70000); shot("standby-warning"); ui.onNodeWithText("Stay connected").performClick(); ui.waitUntil(8000) { Hail.standbyAt == 0L }; assertTrue(Hail.connected)
            see("Disconnecting in", 70000); ui.waitUntil(40000) { Hail.asleep }; see("is in standby"); shot("standby"); ui.onNodeWithTag("draft").assertTextContains("Half a tex", substring = true)
            ui.waitUntil(40000) { Hail.connected }; assertFalse(Hail.asleep); ui.onNodeWithTag("draft").assertTextContains("Half a tex", substring = true)
            ui.onNodeWithContentDescription("Send").performClick(); see("Copy: Half a tex", 30000); assertEquals("", Hail.draft(alex)); shot("after-standby")
        }
    }
}
