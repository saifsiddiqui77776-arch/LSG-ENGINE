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

/** Runs on a physical phone using the actual native Designer and compositor. */
@RunWith(AndroidJUnit4::class)
class Phase34DesignerDeviceTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private var activity: MainActivity? = null
    private fun state() = JSONObject(checkNotNull(activity).nativeDesignerSnapshot())
    private fun await(label: String, predicate: () -> Boolean) {
        val deadline = SystemClock.uptimeMillis() + 30000
        while (SystemClock.uptimeMillis() < deadline) {
            if (predicate()) return
            SystemClock.sleep(40)
        }
        assertTrue("$label state=${state()}", predicate())
    }
    private fun inject(action: Int, x: Float, y: Float, down: Long) {
        val event = MotionEvent.obtain(down, SystemClock.uptimeMillis(), action, x, y, 0)
        event.source = InputDevice.SOURCE_TOUCHSCREEN
        try { assertTrue(instrumentation.uiAutomation.injectInputEvent(event, true)) }
        finally { event.recycle() }
    }
    private fun tap(x: Float, y: Float) {
        val down = SystemClock.uptimeMillis()
        inject(MotionEvent.ACTION_DOWN, x, y, down)
        SystemClock.sleep(40)
        inject(MotionEvent.ACTION_UP, x, y, down)
    }
    private fun tapToolbar(name: String) {
        // Exact native hit geometry is published from the rendered widget tree.
        val s = state()
        tap(s.getDouble(name + "X").toFloat(), s.getDouble(name + "Y").toFloat())
    }
    @Test fun designerEditsSavesReopensPreviewsAndSurvivesSurfaceLoss() {
        val evidence = File(instrumentation.targetContext.filesDir, "phase34-acceptance").apply { mkdirs() }
        // Preserve existing user content; this test owns only its explicit acceptance document.
        ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
            .putExtra("lsg.renderer", "designer").putExtra("lsg.designer-acceptance", true)).use { scenario ->
            scenario.onActivity { activity = it }
            fun awaitWindow() {
                await("Focused landscape window matches native surface") {
                    var ready = false
                    val s = state()
                    scenario.onActivity {
                        val decor = it.window.decorView
                        ready = it.hasWindowFocus() && decor.width > decor.height &&
                            decor.width == s.optInt("surfaceW") && decor.height == s.optInt("surfaceH")
                    }
                    ready
                }
                val frame = state().getLong("frame")
                await("Fresh frames in settled window") { state().optLong("frame") > frame + 10 }
            }
            await("Designer presents") { state().optLong("frame") > 30 && state().optInt("nodes") == 5 }
            awaitWindow()
            val initial = state()
            assertEquals(0, initial.getInt("errors"))
            assertEquals(4, initial.getInt("fonts"))
            assertTrue(initial.getDouble("previewW") > 100)
            val x = initial.getDouble("buttonX").toFloat()
            val y = initial.getDouble("buttonY").toFloat()
            val down = SystemClock.uptimeMillis()
            inject(MotionEvent.ACTION_DOWN, x, y, down)
            for (i in 1..12) {
                inject(MotionEvent.ACTION_MOVE, x + i * 2f, y + i, down)
                SystemClock.sleep(16)
            }
            inject(MotionEvent.ACTION_UP, x + 24, y + 12, down)
            await("Drag edits selected button") { state().optInt("selected") == 3 && state().optDouble("buttonX") > x + 15 }
            tapToolbar("save")
            await("Document saved") { state().optInt("dirty") == 0 }
            val saved = state()
            val file = File(instrumentation.targetContext.filesDir, "ui/Acceptance.lui.json")
            assertTrue(file.isFile)
            val json = JSONObject(file.readText())
            assertEquals(5, json.getJSONArray("nodes").length())
            tapToolbar("undo")
            await("Undo restores previous layout") { state().optInt("dirty") == 1 }
            tapToolbar("open")
            await("Open restores saved layout") { state().optInt("dirty") == 0 }
            assertEquals(saved.getDouble("buttonX"), state().getDouble("buttonX"), 1.0)
            tapToolbar("previewTool")
            await("Interactive preview") { state().optInt("interactive") == 1 }
            val preview = state()
            tap(preview.getDouble("buttonX").toFloat(), preview.getDouble("buttonY").toFloat())
            await("Actual game button action") { state().optInt("actions") == 1 }
            repeat(5) {
                val frame = state().getLong("frame")
                scenario.moveToState(Lifecycle.State.CREATED)
                scenario.moveToState(Lifecycle.State.RESUMED)
                awaitWindow()
                await("Fresh frames after resume") { state().optLong("frame") > frame + 5 }
                assertEquals(0, state().getInt("errors"))
                assertEquals(1, state().getInt("actions"))
            }
            instrumentation.waitForIdleSync()
            SystemClock.sleep(250)
            var captured: Bitmap? = null
            await("Compositor screenshot matches landscape surface") {
                captured?.recycle()
                captured = instrumentation.uiAutomation.takeScreenshot()
                val current = state()
                captured?.let { it.width == current.optInt("surfaceW") && it.height == current.optInt("surfaceH") } == true
            }
            val bitmap = checkNotNull(captured)
            val s = state()
            val left = s.getDouble("previewX").toInt().coerceIn(0, bitmap.width - 1)
            val top = s.getDouble("previewY").toInt().coerceIn(0, bitmap.height - 1)
            val right = (left + s.getDouble("previewW").toInt()).coerceAtMost(bitmap.width)
            val bottom = (top + s.getDouble("previewH").toInt()).coerceAtMost(bitmap.height)
            var bright = 0
            for (py in top until bottom) for (px in left until right) {
                val color = bitmap.getPixel(px, py)
                if (((color shr 16) and 255) > 150 && ((color shr 8) and 255) > 150 && (color and 255) > 150) bright++
            }
            File(evidence, "Designer.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            bitmap.recycle()
            File(evidence, "Designer.txt").writeText("initial=$initial\nsaved=$saved\nfinal=$s\nbright=$bright\n")
            File(evidence, "Menu.lui.json").writeText(file.readText())
            assertTrue("Preview has actual text pixels: $bright state=$s", bright > 100)
        }
    }
}
