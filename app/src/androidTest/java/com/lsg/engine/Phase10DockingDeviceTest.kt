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

/** Real input through GameActivity; recreation reopens the persisted native workspace. */
@RunWith(AndroidJUnit4::class)
class Phase10DockingDeviceTest {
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
    private fun point(id: String, content: Boolean = false, x: Double = .2, y: Double = .5): Pair<Float, Float> {
        val rect = state().getJSONObject("rects").getJSONArray(id)
        val start = if (content) 4 else 0
        return Pair((rect.getDouble(start) + rect.getDouble(start + 2) * x).toFloat(),
            (rect.getDouble(start + 1) + rect.getDouble(start + 3) * y).toFloat())
    }
    private fun gesture(from: Pair<Float, Float>, to: Pair<Float, Float> = from) {
        instrumentation.waitForIdleSync()
        val down = SystemClock.uptimeMillis()
        fun send(action: Int, point: Pair<Float, Float>) {
            val event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, point.first, point.second, 0)
            event.source = InputDevice.SOURCE_TOUCHSCREEN
            try { assertTrue(instrumentation.uiAutomation.injectInputEvent(event, true)) }
            finally { event.recycle() }
        }
        send(MotionEvent.ACTION_DOWN, from)
        repeat(12) { step ->
            val alpha = (step + 1) / 12f
            send(MotionEvent.ACTION_MOVE, Pair(from.first + (to.first - from.first) * alpha, from.second + (to.second - from.second) * alpha))
            SystemClock.sleep(16)
        }
        send(MotionEvent.ACTION_UP, to)
    }
    @Test fun dragDockFloatRestartAndLifecycle() {
        val evidence = File(instrumentation.targetContext.filesDir, "phase10-acceptance").apply { mkdirs() }
        val layoutFile = File(instrumentation.targetContext.filesDir, "EditorLayout.json")
        val previousLayout = if (layoutFile.exists()) layoutFile.readBytes() else null
        layoutFile.delete()
        val report = StringBuilder()
        try {
            ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
                .putExtra("lsg.renderer", "docking")).use { scenario ->
                scenario.onActivity { activity = it }
                await("docking presents") { state().optBoolean("docking") && state().optLong("frame") > 30 }
                assertEquals(0, state().getInt("errors"))
                report.append("initial=${state()}\n")
                val target = point("Viewport", content = true, x = .5, y = .97)
                gesture(point("Outliner"), target)
                await("Outliner docks below Viewport") {
                    val rects = state().getJSONObject("rects")
                    rects.getJSONArray("Outliner").getDouble(5) > rects.getJSONArray("Viewport").getDouble(5)
                }
                // Drop in the top workspace menu margin, outside every dock area.
                val snapshot = state()
                gesture(point("Details"), Pair(snapshot.getDouble("windowX").toFloat() + 300f, snapshot.getDouble("windowY").toFloat()))
                await("Details floats") { state().getJSONObject("layout").getJSONObject("tabs").getJSONObject("Details").getInt("placement") == 1 }
                await("layout reaches atomic disk file") { layoutFile.exists() && JSONObject(layoutFile.readText()).getJSONObject("tabs").getJSONObject("Details").getInt("placement") == 1 }
                val expected = state().getJSONObject("layout").toString()
                val generation = state().getInt("workspace")
                report.append("modified=${state()}\n")
                File(evidence, "EditorLayout.json").writeText(layoutFile.readText())
                instrumentation.waitForIdleSync()
                SystemClock.sleep(250)
                val bitmap = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
                var bright = 0
                val rect = state().getJSONObject("rects").getJSONArray("Details")
                val left = rect.getDouble(0).toInt().coerceIn(0, bitmap.width - 1)
                val top = rect.getDouble(1).toInt().coerceIn(0, bitmap.height - 1)
                val right = (rect.getDouble(0) + rect.getDouble(2)).toInt().coerceIn(left, bitmap.width)
                val bottom = (rect.getDouble(1) + rect.getDouble(3)).toInt().coerceIn(top, bitmap.height)
                for (y in top until bottom) for (x in left until right) {
                    val pixel = bitmap.getPixel(x, y)
                    if (((pixel shr 16) and 255) > 150 && ((pixel shr 8) and 255) > 150 && (pixel and 255) > 150) bright++
                }
                assertTrue("floating header has compositor text: $bright", bright > 100)
                File(evidence, "DockedAndFloating.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
                bitmap.recycle()
                scenario.recreate()
                scenario.onActivity { activity = it }
                await("new native workspace restores saved layout") { state().optBoolean("docking") && state().optInt("workspace") != generation && state().optLong("frame") > 15 && state().getJSONObject("layout").toString() == expected }
                repeat(20) { cycle ->
                    val frame = state().getLong("frame")
                    scenario.moveToState(Lifecycle.State.CREATED)
                    scenario.moveToState(Lifecycle.State.RESUMED)
                    await("fresh frame after surface $cycle") { state().optLong("frame") > frame + 3 }
                    assertEquals(expected, state().getJSONObject("layout").toString())
                    assertEquals(0, state().getInt("errors"))
                }
                report.append("restored=${state()}\nbrightHeaderPixels=$bright\n")
                File(evidence, "Docking.txt").writeText(report.toString())
            }
        } finally {
            if (previousLayout == null) layoutFile.delete() else layoutFile.writeBytes(previousLayout)
        }
    }
}
