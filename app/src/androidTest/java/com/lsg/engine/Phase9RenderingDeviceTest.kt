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

/** Actual compositor text and RHI resource recovery; language appearance also needs visual review. */
@RunWith(AndroidJUnit4::class)
class Phase9RenderingDeviceTest {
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
    private fun tapSetting(name: String) {
        val snapshot = state()
        val down = SystemClock.uptimeMillis()
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
            val event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action,
                snapshot.getDouble(name + "X").toFloat(), snapshot.getDouble(name + "Y").toFloat(), 0)
            event.source = InputDevice.SOURCE_TOUCHSCREEN
            try { assertTrue("setting touch injected", instrumentation.uiAutomation.injectInputEvent(event, true)) }
            finally { event.recycle() }
            SystemClock.sleep(50)
        }
    }
    @Test fun multilingualSdfPixelsAndTwentySurfaceRecreations() {
        val evidence = File(instrumentation.targetContext.filesDir, "phase9-acceptance").apply { mkdirs() }
        ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
            .putExtra("lsg.renderer", "gallery")).use { scenario ->
            scenario.onActivity { activity = it }
            await("RHI text gallery presents") { state().optInt("fonts") == 4 && state().optLong("frame") > 60 }
            val initial = state()
            assertEquals(0, initial.getInt("errors"))
            assertTrue(initial.getInt("pages") in 1..8)
            assertTrue(initial.getInt("quads") > initial.getInt("live"))
            instrumentation.waitForIdleSync()
            SystemClock.sleep(250)
            val bitmap = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
            val x0 = initial.getDouble("languageX").toInt().coerceIn(0, bitmap.width - 1)
            val y0 = initial.getDouble("languageY")
            val line = initial.getDouble("languageLine")
            val x1 = (x0 + 340 * initial.getDouble("scale")).toInt().coerceAtMost(bitmap.width)
            val report = StringBuilder("initial=$initial\n")
            for (language in 0..3) {
                var bright = 0
                val top = (y0 + line * language).toInt().coerceIn(0, bitmap.height - 1)
                val bottom = (y0 + line * (language + 1)).toInt().coerceIn(top, bitmap.height)
                for (y in top until bottom) for (x in x0 until x1) {
                    val pixel = bitmap.getPixel(x, y)
                    if (((pixel shr 16) and 255) > 150 && ((pixel shr 8) and 255) > 150 && (pixel and 255) > 150) bright++
                }
                report.append("language=$language brightPixels=$bright\n")
                assertTrue("language $language contains compositor glyph pixels: $bright", bright > 100)
            }
            File(evidence, "Multilingual.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            bitmap.recycle()
            repeat(20) { cycle ->
                val frame = state().getLong("frame")
                scenario.moveToState(Lifecycle.State.CREATED)
                scenario.moveToState(Lifecycle.State.RESUMED)
                await("fresh frame after cycle $cycle") { state().optLong("frame") > frame + 5 }
                val snapshot = state()
                assertEquals("RHI errors after cycle $cycle", 0, snapshot.getInt("errors"))
                assertEquals(5000, snapshot.getInt("rows"))
                assertEquals(4, snapshot.getInt("fonts"))
                report.append("cycle=$cycle $snapshot\n")
            }
            val initialDensity = state().getInt("touch")
            repeat(2) { toggle ->
                tapSetting("density")
                val expected = if (toggle == 0) 1 - initialDensity else initialDensity
                await("density toggles through actual pointer input") { state().optInt("touch") == expected }
                report.append("density=$toggle ${state()}\n")
            }
            for (scale in listOf(1.5, 2.0, 1.0)) {
                tapSetting("scale")
                await("UI scale $scale presents fresh frames") { state().optDouble("uiScale") == scale && state().optInt("quads") > 0 }
                val frame = state().getLong("frame")
                await("scaled layout settles") { state().optLong("frame") > frame + 10 }
                val snapshot = state()
                assertEquals(0, snapshot.getInt("errors"))
                assertEquals(5000, snapshot.getInt("rows"))
                assertTrue("scaled tree stays visible", snapshot.getDouble("treeH") > 30)
                assertTrue("scaled rows stay bounded", snapshot.getInt("live") < 100)
                instrumentation.waitForIdleSync()
                SystemClock.sleep(250)
                val scaled = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
                File(evidence, "Scale${(scale * 100).toInt()}.png").outputStream().use { scaled.compress(Bitmap.CompressFormat.PNG, 100, it) }
                scaled.recycle()
                report.append("uiScale=$scale $snapshot\n")
            }
            File(evidence, "Rendering.txt").writeText(report.toString())
        }
    }
}
