package com.lsg.engine

import android.content.Intent
import android.content.pm.ActivityInfo
import android.graphics.Bitmap
import android.os.SystemClock
import android.util.Log
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import kotlin.math.abs
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith

/** Runs on the phone only. Real drivers, source edits, pipeline preservation and fallback. */
@RunWith(AndroidJUnit4::class)
class Phase7ShaderDeviceTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val root get() = instrumentation.targetContext.filesDir
    private val images get() = File(root, "shader-acceptance")
    private val fragment get() = File(root, "shaders/LitCube.frag")
    private var activity: MainActivity? = null

    private fun await(label: String, predicate: () -> Boolean) {
        val deadline = SystemClock.uptimeMillis() + 30000
        while (!predicate() && SystemClock.uptimeMillis() < deadline) SystemClock.sleep(30)
        assertTrue("$label backend=${activity?.lastShaderBackend} revision=${activity?.lastShaderRevision} error=${activity?.lastShaderError}", predicate())
    }

    private fun launch(backend: String, fallback: Boolean = false): ActivityScenario<MainActivity> {
        val scenario = ActivityScenario.launch<MainActivity>(Intent(instrumentation.targetContext, MainActivity::class.java)
            .putExtra("lsg.renderer", backend).putExtra("lsg.shader-acceptance", true)
            .putExtra("lsg.fail-vulkan", fallback))
        scenario.onActivity { activity = it }
        await("runtime reload applied") { (activity?.lastShaderRevision ?: -1) >= 1 }
        return scenario
    }

    private fun image(backend: String, revision: Long): ByteArray {
        val file = File(images, "$backend-$revision.rgba")
        await("fixed-time image $backend-$revision") { file.length() == 512L * 384 * 4 }
        return file.readBytes()
    }

    private fun save(text: String) {
        val temp = File(fragment.parentFile, "LitCube.frag.test-edit")
        temp.writeText(text)
        assertTrue("atomic shader save", temp.renameTo(fragment))
    }

    private fun bannerVisible(view: View): Boolean {
        if (view is TextView && view.contentDescription == "Shader compile error")
            return view.visibility == View.VISIBLE && view.text.startsWith("SHADER ERROR")
        if (view is ViewGroup) for (index in 0 until view.childCount)
            if (bannerVisible(view.getChildAt(index))) return true
        return false
    }

    private fun screenshot(name: String) {
        instrumentation.waitForIdleSync()
        // View visibility publishes before SurfaceFlinger presents its next buffer.
        SystemClock.sleep(250)
        val bitmap = checkNotNull(instrumentation.uiAutomation.takeScreenshot())
        if (name.endsWith("error-banner")) {
            var red = 0
            for (y in 0 until minOf(bitmap.height, 600) step 2)
                for (x in 0 until bitmap.width step 2) {
                    val pixel = bitmap.getPixel(x, y)
                    val r = (pixel shr 16) and 255
                    val g = (pixel shr 8) and 255
                    val b = pixel and 255
                    if (r > 90 && r > g * 2 && r > b * 2) red++
                }
            assertTrue("red error banner is present in compositor screenshot ($red red samples)", red > 1000)
        }
        File(images, "$name.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
        bitmap.recycle()
    }

    private fun assertForeground(bytes: ByteArray) {
        val colors = HashSet<Int>()
        for (i in bytes.indices step 4) {
            assertEquals("opaque alpha", 255, bytes[i + 3].toInt() and 255)
            colors.add(((bytes[i].toInt() and 255) shl 16) or
                ((bytes[i + 1].toInt() and 255) shl 8) or (bytes[i + 2].toInt() and 255))
        }
        assertTrue("nontrivial foreground ${colors.size}", colors.size > 128)
    }

    @Test fun liveEditErrorRecoveryAndBackendImageThreshold() {
        images.mkdirs()
        val reference = mutableMapOf<String, ByteArray>()
        var original: String? = null
        try {
            for (backend in listOf("Vulkan", "GLES")) {
                // Remove only this test's old evidence; live rendering must create every image anew.
                images.listFiles()?.filter { it.name.startsWith("$backend-") }?.forEach { it.delete() }
                launch(if (backend == "GLES") "gles-cube" else "vulkan").use { scenario ->
                    assertEquals("requested backend", backend, activity?.lastShaderBackend)
                    val beforeRevision = checkNotNull(activity).lastShaderRevision
                    val before = image(backend, beforeRevision)
                    assertForeground(before)
                    reference[backend] = before
                    original = fragment.readText()
                    val edited = checkNotNull(original).replace("ambient + diffuse + specular", "(ambient + diffuse + specular) * vec3(0.2, 1.0, 0.2)")
                    assertNotEquals("visible edit marker exists", original, edited)
                    save(edited)
                    await("visible edit compiled") { checkNotNull(activity).lastShaderRevision > beforeRevision }
                    val changedRevision = checkNotNull(activity).lastShaderRevision
                    val changed = image(backend, changedRevision)
                    assertFalse("source edit changes actual pixels", before.contentEquals(changed))
                    screenshot("$backend-live-edit")
                    save("#version 450\n#error Phase7 deliberate error\n" + edited.substringAfter('\n'))
                    await("compiler error surfaced") { checkNotNull(activity).lastShaderError.isNotEmpty() }
                    assertEquals("failed edit retains revision", changedRevision, checkNotNull(activity).lastShaderRevision)
                    var visible = false
                    scenario.onActivity { visible = bannerVisible(it.window.decorView) }
                    assertTrue("red error banner is visible", visible)
                    screenshot("$backend-error-banner")
                    save(checkNotNull(original))
                    await("error clears after repair") { checkNotNull(activity).lastShaderError.isEmpty() && checkNotNull(activity).lastShaderRevision > changedRevision }
                    assertArrayEquals("repair restores fixed-time pixels", before, image(backend, checkNotNull(activity).lastShaderRevision))
                    screenshot("$backend-recovered")
                }
            }
        } finally {
            original?.let { save(it) }
        }
        val vulkan = checkNotNull(reference["Vulkan"])
        val gles = checkNotNull(reference["GLES"])
        var error = 0L
        var bad = 0
        for (i in vulkan.indices step 4) {
            var maximum = 0
            for (channel in 0..2) {
                val delta = abs((vulkan[i + channel].toInt() and 255) - (gles[i + channel].toInt() and 255))
                error += delta
                maximum = maxOf(maximum, delta)
            }
            if (maximum > 16) bad++
        }
        val mean = error.toDouble() / (512 * 384 * 3)
        val fraction = bad.toDouble() / (512 * 384)
        val report = "meanRGB=$mean/255 badPixelFraction=$fraction thresholdMean=2 thresholdBad=0.01\n"
        File(images, "Comparison.txt").writeText(report)
        Log.i("LSGShaderTests", report)
        assertTrue(report, mean <= 2.0 && fraction <= 0.01)
    }

    @Test fun realOrientationAndAutomaticFallback() {
        images.mkdirs()
        val report = StringBuilder()
        for (fallback in listOf(false, true)) launch("vulkan", fallback = fallback).use { scenario ->
            val backend = if (fallback) "GLES" else "Vulkan"
            assertEquals("selected backend after initialization", backend, activity?.lastShaderBackend)
            var initial = -1
            scenario.onActivity {
                it.requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
                @Suppress("DEPRECATION")
                initial = it.windowManager.defaultDisplay.rotation
            }
            await("landscape transform settles") {
                var current = initial
                scenario.onActivity {
                    @Suppress("DEPRECATION")
                    current = it.windowManager.defaultDisplay.rotation
                }
                if (current == 1 || current == 3) { initial = current; true } else false
            }
            // Force the opposite landscape transform and verify the display actually changes.
            scenario.onActivity { it.requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE }
            var rotated = initial
            await("actual display transform changes") {
                scenario.onActivity {
                    @Suppress("DEPRECATION")
                    rotated = it.windowManager.defaultDisplay.rotation
                }
                rotated != initial
            }
            screenshot("$backend-rotated")
            assertEquals("backend remains active after rotation", backend, activity?.lastShaderBackend)
            assertEquals("no shader errors after rotation", "", activity?.lastShaderError)
            report.append("backend=$backend fallback=$fallback initialRotation=$initial rotatedRotation=$rotated\n")
            scenario.onActivity { it.requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE }
        }
        File(images, "Orientation.txt").writeText(report.toString())
    }
}
