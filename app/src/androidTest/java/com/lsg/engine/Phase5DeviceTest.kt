package com.lsg.engine

import android.content.pm.ActivityInfo
import android.content.Intent
import android.graphics.Bitmap
import android.os.SystemClock
import android.text.Selection
import android.util.Log
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Surface
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.lifecycle.Lifecycle
import java.io.File
import org.junit.After
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith

/** Real GameActivity/JNI/surface tests. Injected devices do not certify physical peripherals. */
@RunWith(AndroidJUnit4::class)
class Phase5DeviceTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val automation get() = instrumentation.uiAutomation
    private lateinit var scenario: ActivityScenario<MainActivity>
    private lateinit var activity: MainActivity
    private var downTime = 0L
    private var width = 0f
    private var height = 0f
    private var density = 1f

    @Before fun launch() {
        scenario = ActivityScenario.launch(Intent(instrumentation.targetContext, MainActivity::class.java)
            .putExtra("lsg.renderer", "gles"))
        scenario.onActivity { activity = it }
        await("native surface ready") { it[10] == 1L && it[6] > it[7] && it[0] > 3 }
        // The first injected event can be delayed while the window settles; never
        // inject into a decor that has no size or no window focus yet.
        val deadline = SystemClock.uptimeMillis() + 8000
        var focused = false
        do {
            main {
                width = activity.window.decorView.width.toFloat()
                height = activity.window.decorView.height.toFloat()
                density = activity.resources.displayMetrics.density
                focused = activity.window.decorView.hasWindowFocus() && activity.hasWindowFocus()
            }
            if (focused && width > 0 && height > 0) break
            SystemClock.sleep(25)
        } while (SystemClock.uptimeMillis() < deadline)
        assertTrue("decor laid out and focused (${width}x$height focused=$focused)",
            focused && width > 0 && height > 0)
        // The first UiAutomation injection can be dropped while the window's
        // input channel is still registering, and can block for about half a
        // second before it reaches the window. Retry here so tap timestamps in
        // the tests reflect real input, not window startup.
        val warm = DebugInputProbe.snapshot()
        var warmed = false
        val warmDeadline = SystemClock.uptimeMillis() + 8000
        while (!warmed && SystemClock.uptimeMillis() < warmDeadline) {
            val warmPoint = listOf(width * 0.5f to height * 0.5f)
            begin(warmPoint)
            end(warmPoint)
            SystemClock.sleep(100)
            warmed = DebugInputProbe.snapshot()[1] > warm[1] && DebugInputProbe.snapshot()[2] == 0L
        }
        assertTrue("warm-up touch reaches native", warmed)
        await("warm-up tap finishes") { it[2] == 0L }
        SystemClock.sleep(400)
    }

    @After fun close() {
        if (::scenario.isInitialized) scenario.close()
    }

    private fun main(block: () -> Unit) = instrumentation.runOnMainSync(block)

    private fun await(label: String, timeout: Long = 8000, predicate: (LongArray) -> Boolean): LongArray {
        val deadline = SystemClock.uptimeMillis() + timeout
        var state = DebugInputProbe.snapshot()
        while (!predicate(state) && SystemClock.uptimeMillis() < deadline) {
            SystemClock.sleep(25)
            state = DebugInputProbe.snapshot()
        }
        assertTrue("$label: ${state.joinToString()}", predicate(state))
        return state
    }

    private fun screenshot(name: String) {
        val image = checkNotNull(automation.takeScreenshot())
        File(activity.cacheDir, "Phase5-$name.png").outputStream().use {
            image.compress(Bitmap.CompressFormat.PNG, 100, it)
        }
        image.recycle()
        Log.i("LSGDeviceTests", "$name ${DebugInputProbe.snapshot().joinToString()}")
    }

    private fun findEditor(view: View): InputDiagnosticEditText? {
        if (view is InputDiagnosticEditText) return view
        if (view is ViewGroup) for (index in 0 until view.childCount) {
            findEditor(view.getChildAt(index))?.let { return it }
        }
        return null
    }

    private fun editor() = checkNotNull(findEditor(activity.window.decorView))

    private fun key(code: Int, action: Int, source: Int = InputDevice.SOURCE_KEYBOARD) {
        val now = SystemClock.uptimeMillis()
        val event = KeyEvent(now, now, action, code, 0, 0, -1, 0, 0, source)
        assertTrue("inject key $code/$action", automation.injectInputEvent(event, true))
    }

    private fun press(code: Int) {
        key(code, KeyEvent.ACTION_DOWN)
        key(code, KeyEvent.ACTION_UP)
    }

    private fun touch(action: Int, points: List<Pair<Float, Float>>) {
        if (action == MotionEvent.ACTION_DOWN) downTime = SystemClock.uptimeMillis()
        val properties = Array(points.size) { index ->
            MotionEvent.PointerProperties().apply { id = index; toolType = MotionEvent.TOOL_TYPE_FINGER }
        }
        val coords = Array(points.size) { index ->
            MotionEvent.PointerCoords().apply {
                x = points[index].first; y = points[index].second; pressure = 1f; size = 0.1f
            }
        }
        val event = MotionEvent.obtain(downTime, SystemClock.uptimeMillis(), action, points.size,
            properties, coords, 0, 0, 1f, 1f, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0)
        // Async injection keeps down/up in one input batch; sync mode can wait a
        // whole second on the first touch, which turns a tap into a long press.
        try { assertTrue("inject touch $action", automation.injectInputEvent(event, false)) }
        finally { event.recycle() }
    }

    private fun begin(points: List<Pair<Float, Float>>) {
        touch(MotionEvent.ACTION_DOWN, points.take(1))
        for (index in 1 until points.size) touch(MotionEvent.ACTION_POINTER_DOWN or
            (index shl MotionEvent.ACTION_POINTER_INDEX_SHIFT), points.take(index + 1))
    }

    private fun end(points: List<Pair<Float, Float>>) {
        for (index in points.lastIndex downTo 1) touch(MotionEvent.ACTION_POINTER_UP or
            (index shl MotionEvent.ACTION_POINTER_INDEX_SHIFT), points.take(index + 1))
        touch(MotionEvent.ACTION_UP, points.take(1))
        await("all contacts released") { it[2] == 0L }
    }

    private fun gestureCounter(type: Int, phase: Int) = 24 + type * 4 + phase

    private fun assertGesture(type: Int, phase: Int, before: LongArray) {
        val index = gestureCounter(type, phase)
        await("gesture $type/$phase reached native recognizer") { it[index] > before[index] }
    }

    @Test fun tapDoubleTapHoldDragAndCancelReachNative() {
        val point = listOf(width * 0.4f to height * 0.6f)
        var before = DebugInputProbe.snapshot()
        begin(point); SystemClock.sleep(50); end(point)
        assertGesture(0, 2, before)
        begin(point); SystemClock.sleep(50); end(point)
        assertGesture(1, 2, before)
        SystemClock.sleep(350)
        before = DebugInputProbe.snapshot()
        begin(point); SystemClock.sleep(650)
        assertGesture(2, 0, before)
        end(point)
        assertGesture(2, 2, before)
        before = DebugInputProbe.snapshot()
        begin(point)
        val moved = listOf(point[0].first + 100 * density to point[0].second)
        touch(MotionEvent.ACTION_MOVE, moved)
        assertGesture(3, 0, before)
        touch(MotionEvent.ACTION_CANCEL, moved)
        assertGesture(3, 3, before)
        await("cancel clears active contacts") { it[2] == 0L }
        assertEquals("new injected contacts must not be stale", before[4], DebugInputProbe.snapshot()[4])
        screenshot("single-touch")
    }

    @Test fun pinchRotateAndTwoThreeFingerSwipesFinishWithoutStuckContacts() {
        val cx = width * 0.4f
        val cy = height * 0.55f
        var before = DebugInputProbe.snapshot()
        var points = listOf(cx - 45 * density to cy, cx + 45 * density to cy)
        begin(points)
        points = listOf(cx - 100 * density to cy - 45 * density,
            cx + 100 * density to cy + 45 * density)
        touch(MotionEvent.ACTION_MOVE, points)
        assertGesture(4, 0, before)
        assertGesture(5, 0, before)
        end(points)
        assertGesture(4, 2, before)
        assertGesture(5, 2, before)
        for (count in 2..3) {
            before = DebugInputProbe.snapshot()
            points = List(count) { index -> cx + index * 45 * density to cy }
            begin(points)
            points = points.map { it.first + 80 * density to it.second }
            if (count == 3) {
                // OplusUAH and similar OEM gesture monitors claim three-finger
                // streams on the third pointer down, so the app receives
                // ACTION_CANCEL before any move. Contacts must still clear.
                SystemClock.sleep(100)
                if (DebugInputProbe.snapshot()[2] == 0L) {
                    await("canceled three-finger stream clears contacts") { it[2] == 0L }
                    assertEquals(before[4], DebugInputProbe.snapshot()[4])
                    assumeTrue("system gesture monitor canceled the three-finger stream", false)
                }
            }
            touch(MotionEvent.ACTION_MOVE, points)
            val type = if (count == 2) 6 else 7
            assertGesture(type, 0, before)
            end(points)
            val after = DebugInputProbe.snapshot()
            if (after[gestureCounter(type, 3)] > before[gestureCounter(type, 3)]) {
                // OEM gesture monitors (for example OplusUAH) claim three-finger
                // streams; the framework then cancels the app's touch stream.
                assertEquals(0L, after[2])
                assumeTrue("system gesture monitor stole the $count-finger swipe", false)
            }
            assertGesture(type, 2, before)
            assertEquals(before[4], DebugInputProbe.snapshot()[4])
            screenshot("$count-finger-swipe")
        }
    }

    @Test fun unicodeSelectionCompositionAndBackspaceCrossJni() {
        main { activity.service(0) }
        await("editor layout reaches native") { it[11] > 0 }
        for (suffix in listOf("x", "ह", "😀")) {
            main {
                val edit = editor()
                edit.setText("A$suffix")
                edit.setSelection(edit.length())
                val connection = checkNotNull(edit.onCreateInputConnection(EditorInfo()))
                connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL))
                connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_DEL))
                assertEquals("A", edit.text.toString())
                assertEquals(1, edit.selectionStart)
            }
            await("UTF-8 and selection after deleting $suffix") { it[16] == 1L && it[17] == 1L && it[18] == 1L }
        }
        main {
            val edit = editor()
            edit.setText("Aहिन्दी😀B")
            edit.setSelection(1, edit.length() - 1)
        }
        // With a soft IME shown, system key injection is routed to the IME window,
        // so drive the activity's own key path on the main thread instead.
        main {
            val edit = editor()
            edit.requestFocus()
            assertTrue(edit.hasFocus())
            val now = SystemClock.uptimeMillis()
            activity.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_DOWN,
                KeyEvent.KEYCODE_DEL, 0, 0, -1, 0, 0, InputDevice.SOURCE_KEYBOARD))
            activity.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_UP,
                KeyEvent.KEYCODE_DEL, 0, 0, -1, 0, 0, InputDevice.SOURCE_KEYBOARD))
        }
        main { assertEquals("AB", editor().text.toString()) }
        main {
            val edit = editor()
            edit.setText("A")
            edit.setSelection(1)
        }
        SystemClock.sleep(500)
        main {
            val edit = editor()
            val connection = checkNotNull(edit.onCreateInputConnection(EditorInfo()))
            connection.setComposingText("हिन्दी", 1)
            assertEquals(1, BaseInputConnection.getComposingSpanStart(edit.text))
        }
        await("Hindi composing span and UTF-8 bytes") { it[16] == 19L && it[19] == 1L && it[20] == 7L }
        main {
            val edit = editor()
            val connection = checkNotNull(edit.onCreateInputConnection(EditorInfo()))
            connection.finishComposingText()
            connection.commitText("😀", 1)
        }
        await("supplementary Unicode crosses JNI") { it[16] == 23L && it[17] == 9L && it[19] == -1L }
        main {
            val edit = editor()
            val connection = checkNotNull(edit.onCreateInputConnection(EditorInfo()))
            assertTrue(connection.deleteSurroundingTextInCodePoints(1, 0))
            assertEquals("Aहिन्दी", edit.text.toString())
            assertEquals(7, Selection.getSelectionStart(edit.text))
        }
        await("emoji code point deletion") { it[16] == 19L && it[17] == 7L }
        screenshot("unicode-ime-layout")
    }

    @Test fun clipboardBackAndHapticServicesReachNative() {
        main {
            activity.service(0)
            editor().setText("LSG हिन्दी 😀")
            editor().setSelection(editor().length())
        }
        await("editor visible") { it[11] > 0 }
        press(KeyEvent.KEYCODE_BACK)
        // Some IMEs consume the first Back only to dismiss their own window.
        main { if (editor().visibility == View.VISIBLE) activity.onBackPressedDispatcher.onBackPressed() }
        await("Back hides editable") { it[11] == 0L }
        main {
            activity.service(1)
            editor().setText("")
            activity.service(2)
            assertEquals("LSG हिन्दी 😀", editor().text.toString())
        }
        await("paste UTF-8 snapshot") { it[16] == 27L }
        val before = DebugInputProbe.snapshot()
        press(KeyEvent.KEYCODE_BACK)
        await("system Back reaches native") { it[63] > before[63] }
        main { activity.service(3) }
        await("haptic availability result") { it[21] == 10L && it[22] == 3L }
        Log.i("LSGDeviceTests", "haptic request availability=${DebugInputProbe.snapshot()[23]}; physical vibration unverified")
        screenshot("clipboard-back-haptic")
    }

    @Test fun injectedKeyboardMouseAndGamepadUseNativeMappings() {
        key(KeyEvent.KEYCODE_A, KeyEvent.ACTION_DOWN)
        await("A maps negative") { it[14] == -1000L }
        key(KeyEvent.KEYCODE_D, KeyEvent.ACTION_DOWN)
        await("A and D cancel") { it[14] == 0L }
        key(KeyEvent.KEYCODE_A, KeyEvent.ACTION_UP)
        await("D maps positive") { it[14] == 1000L }
        key(KeyEvent.KEYCODE_D, KeyEvent.ACTION_UP)
        await("release clears axis") { it[14] == 0L }
        key(KeyEvent.KEYCODE_ENTER, KeyEvent.ACTION_DOWN)
        await("Enter maps accept") { it[15] == 1L }
        key(KeyEvent.KEYCODE_ENTER, KeyEvent.ACTION_UP)
        await("Enter release") { it[15] == 0L }
        key(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_DOWN, InputDevice.SOURCE_GAMEPAD)
        await("injected gamepad A maps accept") { it[15] == 1L }
        key(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_UP, InputDevice.SOURCE_GAMEPAD)
        await("gamepad release") { it[15] == 0L }
        val before = DebugInputProbe.snapshot()
        val now = SystemClock.uptimeMillis()
        val properties = arrayOf(MotionEvent.PointerProperties().apply {
            id = 0; toolType = MotionEvent.TOOL_TYPE_MOUSE
        })
        val coords = arrayOf(MotionEvent.PointerCoords().apply {
            x = width / 2; y = height / 2; setAxisValue(MotionEvent.AXIS_VSCROLL, 1f)
        })
        val event = MotionEvent.obtain(now, now, MotionEvent.ACTION_SCROLL, 1, properties, coords,
            0, 0, 1f, 1f, 0, 0, InputDevice.SOURCE_MOUSE, 0)
        try { assertTrue(automation.injectInputEvent(event, true)) } finally { event.recycle() }
        await("injected mouse scroll reaches native") { it[60] > before[60] }
        screenshot("injected-input-mapping")
    }

    @Test fun twentyPauseResumeAndLandscapeCyclesClearHeldInput() {
        val original = activity.requestedOrientation
        try {
            repeat(20) { cycle ->
                key(KeyEvent.KEYCODE_A, KeyEvent.ACTION_DOWN)
                await("held mapping before cycle $cycle") { it[14] == -1000L }
                val point = listOf(width * 0.4f to height * 0.6f)
                begin(point)
                await("held contact before cycle $cycle") { it[2] == 1L }
                // Real Home presses are system-UI moves; ActivityScenario drives
                // the same onPause/onStop pause path deterministically.
                scenario.moveToState(Lifecycle.State.CREATED)
                instrumentation.waitForIdleSync()
                await("pause cancels held input $cycle") { it[10] == 0L && it[14] == 0L && it[2] == 0L }
                scenario.moveToState(Lifecycle.State.RESUMED)
                await("resume cycle $cycle") { it[10] == 1L && it[14] == 0L && it[2] == 0L }
                main {
                    activity.requestedOrientation = if (cycle % 2 == 0)
                        ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE else ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
                }
                instrumentation.waitForIdleSync()
                val expectedRotation = if (cycle % 2 == 0) Surface.ROTATION_270 else Surface.ROTATION_90
                val deadline = SystemClock.uptimeMillis() + 8000
                var rotated = false
                while (!rotated && SystemClock.uptimeMillis() < deadline) {
                    main { rotated = activity.window.decorView.display.rotation == expectedRotation }
                    if (!rotated) SystemClock.sleep(25)
                }
                assertTrue("physical display rotated in cycle $cycle", rotated)
                val frame = DebugInputProbe.snapshot()[0]
                await("render progresses after rotation $cycle") { it[0] > frame + 3 && it[10] == 1L && it[2] == 0L }
                key(KeyEvent.KEYCODE_A, KeyEvent.ACTION_UP)
                touch(MotionEvent.ACTION_UP, point)
                Log.i("LSGDeviceTests", "lifecycle cycle ${cycle + 1}/20 passed")
            }
            screenshot("20-lifecycle-cycles")
        } finally { main { activity.requestedOrientation = original } }
    }
}
