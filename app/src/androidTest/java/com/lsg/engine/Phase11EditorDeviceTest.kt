package com.lsg.engine

import android.content.Intent
import android.graphics.Bitmap
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import androidx.lifecycle.Lifecycle
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith

/** Uses actual retained widgets and the Android text bridge; no test-only edit command. */
@RunWith(AndroidJUnit4::class)
class Phase11EditorDeviceTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private var activity: MainActivity? = null
    private fun state() = JSONObject(checkNotNull(activity).nativeGallerySnapshot())
    private fun await(label: String, predicate: () -> Boolean) {
        val deadline = SystemClock.uptimeMillis() + 45000
        while (SystemClock.uptimeMillis() < deadline) {
            if (predicate()) return
            SystemClock.sleep(50)
        }
        assertTrue("$label snapshot=${state()}", predicate())
    }
    private fun tap(id: String) {
        val rect = state().getJSONObject("controls").getJSONArray(id)
        assertTrue("$id is arranged", rect.getDouble(2) > 0 && rect.getDouble(3) > 0)
        val x = (rect.getDouble(0) + rect.getDouble(2) / 2).toFloat()
        val y = (rect.getDouble(1) + rect.getDouble(3) / 2).toFloat()
        val down = SystemClock.uptimeMillis()
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
            val event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, x, y, 0)
            event.source = InputDevice.SOURCE_TOUCHSCREEN
            try { assertTrue(instrumentation.uiAutomation.injectInputEvent(event, true)) }
            finally { event.recycle() }
            SystemClock.sleep(60)
        }
    }
    @Test fun propertyUndoConsoleSaveRestartAndLifecycle() {
        val files = instrumentation.targetContext.filesDir
        val names = listOf("EditorDocument.lasset", "EditorShellLayout.json", "EditorPreferences.ini",
            "ProjectSettings.ini", "Shortcuts.ini", "Console.ini", "Autosave.lasset", "Recovery.pending")
        val previous = names.associateWith { name -> File(files, name).let { if (it.exists()) it.readBytes() else null } }
        val evidence = File(files, "phase11-acceptance").apply { mkdirs() }
        names.forEach { File(files, it).delete() }
        val report = StringBuilder()
        try {
            ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
                .putExtra("lsg.renderer", "editor")).use { scenario ->
                scenario.onActivity { activity = it }
                await("editor presents") { state().optBoolean("editor") && state().optLong("frame") > 30 }
                assertEquals(0, state().getInt("errors"))
                assertEquals(10, state().getInt("testValue"))
                report.append("initial=${state()}\n")
                val initial = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
                File(evidence, "EditorFrame.png").outputStream().use { initial.compress(Bitmap.CompressFormat.PNG, 100, it) }
                initial.recycle()
                tap("Increment")
                await("reflected value changes") { state().getInt("testValue") == 11 && state().getBoolean("dirty") }
                tap("Undo")
                await("undo restores value and saved state") { state().getInt("testValue") == 10 && !state().getBoolean("dirty") }
                tap("Redo")
                await("redo restores edit") { state().getInt("testValue") == 11 && state().getBoolean("dirty") }
                tap("Save")
                await("save reaches disk") { File(files, "EditorDocument.lasset").exists() && !state().getBoolean("dirty") }
                val generation = state().getInt("workspace")
                scenario.recreate()
                scenario.onActivity { activity = it }
                await("new native workspace reads saved property") {
                    state().optBoolean("editor") && state().optInt("workspace") != generation && state().optLong("frame") > 15 && state().optInt("testValue") == 11
                }
                tap("Cmd")
                await("console is arranged") { state().getJSONObject("controls").getJSONArray("Console").getDouble(2) > 0 }
                val consoleLines = state().getInt("consoleLines")
                tap("Console")
                SystemClock.sleep(500)
                instrumentation.sendStringSync("help")
                SystemClock.sleep(500)
                tap("Run")
                await("console executes help and emits output") {
                    state().optInt("history") > 0 && state().optInt("consoleLines") > consoleLines + 1 &&
                        File(files, "Console.ini").readText().contains("help")
                }
                repeat(20) { cycle ->
                    val frame = state().getLong("frame")
                    scenario.moveToState(Lifecycle.State.CREATED)
                    scenario.moveToState(Lifecycle.State.RESUMED)
                    await("fresh frame after surface $cycle") { state().optLong("frame") > frame + 3 }
                    assertEquals(0, state().getInt("errors"))
                    assertEquals(11, state().getInt("testValue"))
                    report.append("cycle=$cycle before=$frame after=${state().getLong("frame")} errors=0 value=11\n")
                }
                instrumentation.waitForIdleSync()
                val bitmap = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
                var bright = 0
                for (y in 0 until bitmap.height step 2) for (x in 0 until bitmap.width step 2) {
                    val pixel = bitmap.getPixel(x, y)
                    if (((pixel shr 16) and 255) > 150 && ((pixel shr 8) and 255) > 150 && (pixel and 255) > 150) bright++
                }
                assertTrue("editor compositor contains text: $bright", bright > 500)
                val controls = state().getJSONObject("controls")
                val fullMenu = controls.getJSONArray("Menu.File")
                val menu = if (fullMenu.getDouble(2) > 0) fullMenu else controls.getJSONArray("Menu.Compact")
                assertTrue("native menu is visible", menu.getDouble(2) > 0)
                val left = menu.getDouble(0).toInt().coerceIn(0, bitmap.width - 1)
                val top = menu.getDouble(1).toInt().coerceIn(0, bitmap.height - 1)
                val right = (menu.getDouble(0) + menu.getDouble(2)).toInt().coerceIn(left, bitmap.width)
                val bottom = (menu.getDouble(1) + menu.getDouble(3)).toInt().coerceIn(top, bitmap.height)
                var menuText = 0
                for (y in top until bottom) for (x in left until right) {
                    val pixel = bitmap.getPixel(x, y)
                    if (((pixel shr 16) and 255) > 150 && ((pixel shr 8) and 255) > 150 && (pixel and 255) > 150) menuText++
                }
                assertTrue("native editor menu has compositor text: $menuText", menuText > 100)
                File(evidence, "Editor.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
                bitmap.recycle()
                report.append("final=${state()}\nbrightTextSamples=$bright\nmenuTextPixels=$menuText\n")
            }
        } finally {
            try {
                report.append("lastSnapshot=${runCatching { state().toString() }.getOrDefault("unavailable")}\n")
                File(evidence, "Editor.txt").writeText(report.toString())
            } finally {
                names.forEach { name ->
                    val data = previous[name]
                    if (data == null) File(files, name).delete() else File(files, name).writeBytes(data)
                }
            }
        }
    }
}
