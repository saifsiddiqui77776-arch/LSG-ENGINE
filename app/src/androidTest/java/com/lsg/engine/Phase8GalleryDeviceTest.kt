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

/** Phone acceptance: actual native gallery, virtualized rows, touch and presented FPS. */
@RunWith(AndroidJUnit4::class)
class Phase8GalleryDeviceTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private var activity: MainActivity? = null
    private fun state(): JSONObject = JSONObject(checkNotNull(activity).nativeGallerySnapshot())
    private fun await(label: String, predicate: () -> Boolean) {
        val deadline = SystemClock.uptimeMillis() + 30000
        while (SystemClock.uptimeMillis() < deadline) {
            if (predicate()) return
            SystemClock.sleep(30)
        }
        assertTrue("$label snapshot=${state()}", predicate())
    }
    private fun inject(action: Int, x: Float, y: Float, down: Long) {
        val event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, x, y, 0)
        event.source = InputDevice.SOURCE_TOUCHSCREEN
        try { assertTrue("touch injected", instrumentation.uiAutomation.injectInputEvent(event, true)) }
        finally { event.recycle() }
    }
    private fun swipe(snapshot: JSONObject) {
        val x = (snapshot.getDouble("treeX") + snapshot.getDouble("treeW") * 0.6).toFloat()
        val bottom = (snapshot.getDouble("treeY") + snapshot.getDouble("treeH") * 0.85).toFloat()
        val distance = (snapshot.getDouble("treeH") * 0.65).toFloat()
        val down = SystemClock.uptimeMillis()
        inject(MotionEvent.ACTION_DOWN, x, bottom, down)
        for (step in 1..60) {
            inject(MotionEvent.ACTION_MOVE, x, bottom - distance * step / 60, down)
            SystemClock.sleep(16)
        }
        inject(MotionEvent.ACTION_UP, x, bottom - distance, down)
    }
    @Test fun galleryFiveThousandRowsScrollAtSixtyAndResume() {
        val evidence = File(instrumentation.targetContext.filesDir, "phase8-acceptance").apply { mkdirs() }
        ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
            .putExtra("lsg.renderer", "gallery")).use { scenario ->
            scenario.onActivity { activity = it }
            await("gallery initialized") { state().optInt("rows") == 5000 && state().optInt("fps") >= 59 }
            val initial = state()
            assertTrue("bounded visible rows", initial.getInt("live") < 100)
            val samples = mutableListOf<JSONObject>()
            repeat(12) {
                swipe(state())
                val sample = state()
                assertEquals("all rows remain expanded", 5000, sample.getInt("rows"))
                assertTrue("virtualization remains bounded", sample.getInt("live") < 100)
                samples.add(sample)
            }
            assertTrue("touch scrolling advances rows", state().getInt("first") > initial.getInt("first") + 20)
            assertTrue("scrolling reuses row widgets", state().getInt("created") <= initial.getInt("created") + 2)
            val fps = samples.map { it.getInt("fps") }
            val mean = fps.average()
            val report = "samples=${samples.joinToString("\n")}\nmeanPresentedFPS=$mean minimum=${fps.minOrNull()}\n"
            File(evidence, "Scroll.txt").writeText(report)
            assertTrue("sustained 60 FPS (59 minimum mean tolerance): $report", mean >= 59.0)
            assertTrue("no severe scrolling stalls: $report", fps.all { it >= 55 })
            val offset = state().getDouble("offset")
            val frame = state().getLong("frame")
            scenario.moveToState(Lifecycle.State.CREATED)
            scenario.moveToState(Lifecycle.State.RESUMED)
            await("gallery resumes with new frames") { state().optLong("frame") > frame + 90 && state().optInt("fps") >= 59 }
            assertEquals("scroll offset survives surface recreation", offset, state().getDouble("offset"), 1.0)
            instrumentation.waitForIdleSync()
            SystemClock.sleep(250)
            val bitmap = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
            val current = state()
            val x0 = current.getDouble("treeX").toInt().coerceIn(0, bitmap.width - 1)
            val y0 = current.getDouble("treeY").toInt().coerceIn(0, bitmap.height - 1)
            val x1 = (x0 + current.getDouble("treeW").toInt()).coerceAtMost(bitmap.width)
            val y1 = (y0 + current.getDouble("treeH").toInt()).coerceAtMost(bitmap.height)
            var white = 0
            for (y in y0 until y1 step 2) for (x in x0 until x1 step 2) {
                val p = bitmap.getPixel(x, y)
                if (((p shr 16) and 255) > 200 && ((p shr 8) and 255) > 200 && (p and 255) > 200) white++
            }
            assertTrue("compositor contains actual tree text ($white samples)", white > 100)
            File(evidence, "Gallery.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            bitmap.recycle()
            File(evidence, "Resume.txt").writeText(state().toString())
        }
    }
}
