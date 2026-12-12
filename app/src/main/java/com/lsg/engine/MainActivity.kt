package com.lsg.engine

import android.app.AlertDialog
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.hardware.input.InputManager
import android.os.Build
import android.os.Bundle
import android.os.PowerManager
import android.view.Gravity
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import android.widget.Button
import android.widget.Toast
import android.widget.TextView
import android.widget.EditText
import androidx.activity.OnBackPressedCallback
import androidx.core.splashscreen.SplashScreen.Companion.installSplashScreen
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.google.androidgamesdk.GameActivity
import java.io.File

/** Thin platform bridge. The native queue is drained only on the game thread. */
class MainActivity : GameActivity(), InputManager.InputDeviceListener {
    /** Read once by the native loop; also used to keep Phase 5 device tests on their GLES overlay. */
    @androidx.annotation.Keep
    fun useGlesDiagnostics(): Boolean = intent.getStringExtra("lsg.renderer") == "gles" || useSlateUI()

    @androidx.annotation.Keep
    fun useUIDesigner(): Boolean = intent.getStringExtra("lsg.renderer") in listOf(null, "designer")

    @androidx.annotation.Keep
    fun useDesignerAcceptance(): Boolean = BuildConfig.DEBUG && intent.getBooleanExtra("lsg.designer-acceptance", false)

    private fun useSlateUI(): Boolean = useSlateGallery() || useUIDesigner()

    @androidx.annotation.Keep
    fun useSlateGallery(): Boolean = intent.getStringExtra("lsg.renderer") == "gallery"

    @androidx.annotation.Keep
    external fun nativeGallerySnapshot(): String

    @androidx.annotation.Keep
    external fun nativeDesignerSnapshot(): String

    /** The platform editable is an IME bridge; native widgets keep the UI state. */
    @androidx.annotation.Keep
    fun beginSlateTextInput(bytes: ByteArray) {
        runOnUiThread {
            if (!useSlateUI() || isFinishing || isDestroyed) return@runOnUiThread
            textEditor.setText(bytes.toString(Charsets.UTF_8))
            textEditor.setSelection(textEditor.length())
            service(0)
        }
    }

    @androidx.annotation.Keep
    fun useGlesCube(): Boolean = intent.getStringExtra("lsg.renderer") == "gles-cube"

    @androidx.annotation.Keep
    fun useShaderAcceptance(): Boolean = BuildConfig.DEBUG && intent.getBooleanExtra("lsg.shader-acceptance", false)
    @androidx.annotation.Keep
    fun failVulkanForAcceptance(): Boolean = BuildConfig.DEBUG && intent.getBooleanExtra("lsg.fail-vulkan", false)
    @Volatile var lastShaderError: String = ""
        private set
    @Volatile var lastShaderRevision: Long = -1
        private set
    @Volatile var lastShaderBackend: String = ""
        private set

    private external fun nativeDeviceEvent(kind: Int, device: Int, code: Int, value: Float,
        x: Float, y: Float, text: String, start: Int, end: Int, composeStart: Int, composeEnd: Int)
    private external fun nativeStorageResult(id: Int, kind: Int, ok: Boolean, uri: String,
        name: String, path: String, bytes: Long, error: String)

    private fun emit(kind: Int, device: Int = 0, code: Int = 0, value: Float = 0f,
        x: Float = 0f, y: Float = 0f, text: String = "", start: Int = -1, end: Int = -1,
        composeStart: Int = -1, composeEnd: Int = -1) {
        nativeDeviceEvent(kind, device, code, value, x, y, text, start, end, composeStart, composeEnd)
    }

    private lateinit var textEditor: InputDiagnosticEditText
    private lateinit var inputManager: InputManager
    private lateinit var storage: StorageBridge
    private var thermalListener: PowerManager.OnThermalStatusChangedListener? = null
    private var footerTouch = false
    private var footerAction = 0
    private val mouseButtons = mutableMapOf<Int, Int>()
    private var lastEditorBottom = -1
    private var lastInsets: WindowInsetsCompat? = null
    private var shaderBanner: TextView? = null

    @androidx.annotation.Keep
    fun showShaderStatus(error: String, revision: Long, backend: String) {
        runOnUiThread {
            lastShaderError = error
            lastShaderRevision = revision
            lastShaderBackend = backend
            shaderBanner?.apply {
                text = if (error.isEmpty()) "Shader revision $revision" else "SHADER ERROR\n$error"
                visibility = if (error.isEmpty()) View.GONE else View.VISIBLE
            }
        }
    }

    private fun showShaderEditor(stage: String = "frag") {
        val source = File(filesDir, "shaders/LitCube.$stage")
        val original = runCatching { source.readText() }.getOrElse {
            Toast.makeText(this, "Shader sources are still initializing", Toast.LENGTH_SHORT).show()
            return
        }
        val editor = EditText(this).apply {
            setText(original)
            typeface = android.graphics.Typeface.MONOSPACE
            setTextColor(android.graphics.Color.WHITE)
            setBackgroundColor(0xff202020.toInt())
            inputType = android.text.InputType.TYPE_CLASS_TEXT or
                android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE or android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            setHorizontallyScrolling(true)
            minLines = 6
            maxLines = 14
            contentDescription = "Live shader source"
        }
        val dialog = AlertDialog.Builder(this)
            .setTitle("LitCube.$stage — save to reload")
            .setView(editor)
            .setPositiveButton("SAVE", null)
            .setNeutralButton(if (stage == "frag") "VERTEX" else "FRAGMENT") { _, _ ->
                showShaderEditor(if (stage == "frag") "vert" else "frag")
            }
            .setNegativeButton("CANCEL", null).create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
                val temporary = File(source.parentFile, "${source.name}.edit")
                val saved = runCatching {
                    temporary.writeText(editor.text.toString())
                    check(temporary.renameTo(source))
                }.isSuccess
                if (saved) dialog.dismiss()
                else Toast.makeText(this, "Cannot save shader", Toast.LENGTH_SHORT).show()
            }
        }
        dialog.show()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        installSplashScreen()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            window.attributes.layoutInDisplayCutoutMode =
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        }
        super.onCreate(savedInstanceState)
        JavaCrashHandler.install(this)
        JavaCrashHandler.reportPrevious(filesDir)
        storage = StorageBridge(this) { result -> deliverStorageResult(result) }
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
        textEditor = InputDiagnosticEditText(this)
        textEditor.configureEditor(useSlateUI(), { publishText() }, {
            publishText()
            emit(0, code = KeyEvent.KEYCODE_ENTER, value = 1f)
            hideEditor()
        })
        textEditor.apply {
            // Android's real editable/InputConnection preserves composing spans,
            // selection, surrounding-text deletion and hardware Unicode input.
            setTextColor(android.graphics.Color.WHITE)
            setBackgroundColor(0xee242424.toInt())
            visibility = View.GONE
        }
        addContentView(textEditor, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, (64 * resources.displayMetrics.density).toInt(),
            Gravity.TOP))
        if (BuildConfig.DEBUG) {
            shaderBanner = TextView(this).apply {
                setTextColor(android.graphics.Color.WHITE)
                setBackgroundColor(0xeeaa1515.toInt())
                setPadding(12, 8, 12, 8)
                maxLines = 6
                contentDescription = "Shader compile error"
                visibility = View.GONE
            }
            addContentView(shaderBanner, FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.TOP).apply { topMargin = (44 * resources.displayMetrics.density).toInt() })
            val shaderButton = Button(this).apply {
                text = "SHADER"
                contentDescription = "Edit live shader"
                setOnClickListener { showShaderEditor() }
            }
            addContentView(shaderButton, FrameLayout.LayoutParams(
                (100 * resources.displayMetrics.density).toInt(),
                (40 * resources.displayMetrics.density).toInt(), Gravity.TOP or Gravity.START))
            val switch = Button(this).apply {
                // The label names the screen the next tap opens:
                // Vulkan cube -> GLES cube -> input diagnostics -> Vulkan cube.
                text = when {
                    useGlesCube() -> "INPUT"
                    useGlesDiagnostics() -> "CUBE"
                    else -> "GLES"
                }
                contentDescription = "Switch Vulkan cube, GLES cube and input diagnostics"
                setOnClickListener {
                    val next = when {
                        useGlesCube() -> "gles"
                        useGlesDiagnostics() -> "vulkan"
                        else -> "gles-cube"
                    }
                    intent.putExtra("lsg.renderer", next)
                    recreate()
                }
            }
            addContentView(switch, FrameLayout.LayoutParams(
                (88 * resources.displayMetrics.density).toInt(),
                (40 * resources.displayMetrics.density).toInt(), Gravity.TOP or Gravity.END))
            val galleryButton = Button(this).apply {
                text = if (useSlateGallery()) "CUBE" else "GALLERY"
                contentDescription = "Open widget gallery"
                setOnClickListener {
                    intent.putExtra("lsg.renderer", if (useSlateGallery()) "vulkan" else "gallery")
                    recreate()
                }
            }
            addContentView(galleryButton, FrameLayout.LayoutParams(
                (108 * resources.displayMetrics.density).toInt(),
                (40 * resources.displayMetrics.density).toInt(), Gravity.TOP or Gravity.CENTER_HORIZONTAL))
            val designerButton = Button(this).apply {
                text = if (useUIDesigner()) "CUBE" else "DESIGNER"
                contentDescription = "Open UI Designer"
                setOnClickListener {
                    intent.putExtra("lsg.renderer", if (useUIDesigner()) "vulkan" else "designer")
                    recreate()
                }
            }
            addContentView(designerButton, FrameLayout.LayoutParams(
                (112 * resources.displayMetrics.density).toInt(),
                (40 * resources.displayMetrics.density).toInt(), Gravity.TOP or Gravity.CENTER_HORIZONTAL
            ).apply { leftMargin = (220 * resources.displayMetrics.density).toInt() })
        }
        window.decorView.viewTreeObserver.addOnGlobalLayoutListener {
            updateEditorLayout()
        }
        inputManager = getSystemService(Context.INPUT_SERVICE) as InputManager
        inputManager.registerInputDeviceListener(this, null)
        for (id in inputManager.inputDeviceIds) onInputDeviceAdded(id)
        if (Build.VERSION.SDK_INT >= 29) {
            val power = getSystemService(Context.POWER_SERVICE) as PowerManager
            val listener = PowerManager.OnThermalStatusChangedListener { status ->
                emit(9, code = status, value = status.toFloat())
            }
            thermalListener = listener
            power.addThermalStatusListener(mainExecutor, listener)
            emit(9, code = power.currentThermalStatus, value = power.currentThermalStatus.toFloat())
        }
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                if (textEditor.visibility == View.VISIBLE) hideEditor()
                else emit(7, value = 1f)
            }
        })
    }

    private fun publishText() {
        val text = textEditor.text
        emit(6, text = text.toString(), start = textEditor.selectionStart,
            end = textEditor.selectionEnd,
            composeStart = BaseInputConnection.getComposingSpanStart(text),
            composeEnd = BaseInputConnection.getComposingSpanEnd(text))
    }

    /** rootWindowInsets is null while the decor detaches (for example during onPause teardown). */
    private fun stableInsets(): WindowInsetsCompat {
        val current = window.decorView.rootWindowInsets?.let {
            WindowInsetsCompat.toWindowInsetsCompat(it).also { compat -> lastInsets = compat }
        }
        return current ?: lastInsets ?: WindowInsetsCompat.CONSUMED
    }

    private fun updateEditorLayout() {
        val insets = stableInsets()
            .getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout() or
                WindowInsetsCompat.Type.mandatorySystemGestures())
        val scale = kotlin.math.floor(1.5f * resources.displayMetrics.density + 0.5f).toInt().coerceAtLeast(1)
        val params = textEditor.layoutParams as FrameLayout.LayoutParams
        val top = insets.top + 13 * scale
        if (params.topMargin != top || params.leftMargin != insets.left || params.rightMargin != insets.right) {
            params.topMargin = top
            params.leftMargin = insets.left
            params.rightMargin = insets.right
            textEditor.layoutParams = params
        }
        val location = IntArray(2)
        textEditor.getLocationInWindow(location)
        val bottom = if (textEditor.visibility == View.VISIBLE) location[1] + textEditor.height else 0
        if (bottom != lastEditorBottom) {
            lastEditorBottom = bottom
            emit(10, code = 4, value = bottom.toFloat())
        }
    }

    private fun hideEditor() {
        (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager)
            .hideSoftInputFromWindow(textEditor.windowToken, 0)
        textEditor.clearFocus()
        textEditor.visibility = View.GONE
        updateEditorLayout()
        hideSystemUi()
    }

    fun service(action: Int) {
        when (action) {
            0 -> {
                textEditor.visibility = View.VISIBLE
                textEditor.requestFocus()
                textEditor.post {
                    updateEditorLayout()
                    (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager)
                        .showSoftInput(textEditor, InputMethodManager.SHOW_IMPLICIT)
                }
            }
            1 -> {
                val clipboard = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                clipboard.setPrimaryClip(ClipData.newPlainText("LSG", textEditor.text.toString()
                    .ifEmpty { "LSG clipboard test" }))
                emit(6, code = 1, text = "CLIPBOARD COPIED")
            }
            2 -> {
                val clipboard = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                val clip = clipboard.primaryClip
                if (clip != null && clip.itemCount > 0) {
                    textEditor.setText(clip.getItemAt(0).coerceToText(this).take(4096))
                    textEditor.setSelection(textEditor.length())
                    publishText()
                }
            }
            3 -> {
                val performed = window.decorView.performHapticFeedback(
                    android.view.HapticFeedbackConstants.LONG_PRESS)
                emit(10, code = 3, value = if (performed) 1f else 0f, text = "HAPTIC")
            }
            4 -> showStorageMenu()
        }
    }

    private fun showStorageMenu() {
        AlertDialog.Builder(this)
            .setTitle("SAF FILES")
            .setItems(arrayOf("Import document (F3)", "Export editor text (F4)",
                "Choose folder (F5)")) { _, which -> requestStorage(which) }
            .show()
    }

    private fun requestStorage(kind: Int) {
        if (kind == StorageBridge.KindExport) {
            val text = if (::textEditor.isInitialized && textEditor.visibility == View.VISIBLE)
                textEditor.text.toString() else "LSG ENGINE export test\n"
            val source = File(cacheDir, "lsg-export.txt")
            if (!runCatching { source.writeText(text) }.isSuccess) {
                Toast.makeText(this, "Cannot write export file", Toast.LENGTH_SHORT).show()
                return
            }
            if (!storage.request(kind, source, source.name))
                Toast.makeText(this, "Picker busy", Toast.LENGTH_SHORT).show()
        } else if (!storage.request(kind)) {
            Toast.makeText(this, "Picker busy", Toast.LENGTH_SHORT).show()
        }
    }

    private fun deliverStorageResult(result: StorageResult) {
        nativeStorageResult(result.requestId, result.kind, result.ok, result.uri, result.name,
            result.path, result.bytes, result.error)
        val label = when (result.kind) {
            StorageBridge.KindImport -> "IMPORT"
            StorageBridge.KindExport -> "EXPORT"
            StorageBridge.KindTree -> "TREE"
            else -> "STORAGE"
        }
        val message = if (result.ok) "$label OK: ${result.name.ifEmpty { result.path }}"
        else "$label FAILED: ${result.error}"
        runOnUiThread { Toast.makeText(this, message, Toast.LENGTH_SHORT).show() }
    }

    @Suppress("DEPRECATION")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        if (::storage.isInitialized && storage.onActivityResult(requestCode, resultCode, data))
            return
        super.onActivityResult(requestCode, resultCode, data)
    }

    override fun dispatchTouchEvent(event: MotionEvent): Boolean {
        // Temporary native diagnostic footer, five equal cells. Respect system
        // gesture/cutout insets; no Android UI toolkit is used for engine UI.
        if (!useSlateUI() && event.actionMasked == MotionEvent.ACTION_DOWN) {
            val insets = stableInsets()
                .getInsets(WindowInsetsCompat.Type.systemBars() or
                    WindowInsetsCompat.Type.displayCutout() or
                    WindowInsetsCompat.Type.mandatorySystemGestures())
            val height = window.decorView.height
            footerTouch = event.y >= height - insets.bottom - 40 * resources.displayMetrics.density &&
                event.y < height - insets.bottom && event.x >= insets.left &&
                event.x < window.decorView.width - insets.right && textEditor.visibility != View.VISIBLE
            footerAction = (((event.x - insets.left) /
                (window.decorView.width - insets.left - insets.right).coerceAtLeast(1)) * 5)
                .toInt().coerceIn(0, 4)
        }
        if (footerTouch) {
            if (event.actionMasked == MotionEvent.ACTION_UP) { service(footerAction); footerTouch = false }
            if (event.actionMasked == MotionEvent.ACTION_CANCEL) footerTouch = false
            return true
        }
        if (event.isFromSource(InputDevice.SOURCE_MOUSE)) return dispatchGenericMotionEvent(event)
        return super.dispatchTouchEvent(event)
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode == KeyEvent.KEYCODE_BACK || event.keyCode == KeyEvent.KEYCODE_VOLUME_UP ||
             event.keyCode == KeyEvent.KEYCODE_VOLUME_DOWN) return super.dispatchKeyEvent(event)
        if (useSlateUI() && textEditor.hasFocus()) return textEditor.dispatchKeyEvent(event)
        emit(if (event.isFromSource(InputDevice.SOURCE_GAMEPAD)) 1 else 0, event.deviceId,
            event.keyCode, if (event.action == KeyEvent.ACTION_UP) 0f else 1f,
            event.metaState.toFloat(), event.repeatCount.toFloat())
        if (event.action == KeyEvent.ACTION_UP) when (event.keyCode) {
            KeyEvent.KEYCODE_F2 -> service(0)
            KeyEvent.KEYCODE_F3 -> requestStorage(StorageBridge.KindImport)
            KeyEvent.KEYCODE_F4 -> requestStorage(StorageBridge.KindExport)
            KeyEvent.KEYCODE_F5 -> requestStorage(StorageBridge.KindTree)
        }
        return if (textEditor.hasFocus()) textEditor.dispatchKeyEvent(event) else true
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (event.isFromSource(InputDevice.SOURCE_JOYSTICK)) {
            val device = event.device
            for (range in device?.motionRanges.orEmpty()) {
                if ((range.source and InputDevice.SOURCE_CLASS_JOYSTICK) == 0) continue
                val raw = event.getAxisValue(range.axis)
                val value = if (kotlin.math.abs(raw) <= range.flat) 0f else raw
                emit(2, event.deviceId, range.axis, value)
            }
            return true
        }
        val hover = event.actionMasked == MotionEvent.ACTION_HOVER_ENTER ||
            event.actionMasked == MotionEvent.ACTION_HOVER_MOVE ||
            event.actionMasked == MotionEvent.ACTION_HOVER_EXIT
        emit(if (hover) 5 else 3, event.deviceId, event.actionMasked,
            event.buttonState.toFloat(), event.x, event.y,
            "TOOL ${event.getToolType(0)} P ${event.pressure} T ${event.getAxisValue(MotionEvent.AXIS_TILT)}")
        val previous = mouseButtons[event.deviceId] ?: 0
        val current = if (event.actionMasked == MotionEvent.ACTION_CANCEL) 0 else event.buttonState
        for (button in intArrayOf(1, 2, 4, 8, 16, 32, 64)) {
            if ((previous and button) != (current and button))
                emit(1, event.deviceId, button, if ((current and button) != 0) 1f else 0f)
        }
        if (current == 0) mouseButtons.remove(event.deviceId)
        else mouseButtons[event.deviceId] = current
        if (event.actionMasked == MotionEvent.ACTION_SCROLL) {
            emit(4, event.deviceId, MotionEvent.AXIS_VSCROLL,
                event.getAxisValue(MotionEvent.AXIS_VSCROLL), event.x, event.y)
            emit(4, event.deviceId, MotionEvent.AXIS_HSCROLL,
                event.getAxisValue(MotionEvent.AXIS_HSCROLL), event.x, event.y)
        }
        return true
    }

    override fun onInputDeviceAdded(deviceId: Int) {
        emit(10, deviceId, 1, text = InputDevice.getDevice(deviceId)?.name.orEmpty())
    }
    override fun onInputDeviceChanged(deviceId: Int) {
        mouseButtons.remove(deviceId)
        emit(10, deviceId, 0)
        emit(10, deviceId, 2)
    }
    override fun onInputDeviceRemoved(deviceId: Int) { mouseButtons.remove(deviceId); emit(10, deviceId, 0) }
    override fun onTrimMemory(level: Int) { super.onTrimMemory(level); emit(8, code = level, value = level.toFloat()) }
    @Suppress("DEPRECATION")
    override fun onLowMemory() { super.onLowMemory(); emit(8, code = 80, value = 80f) }
    override fun onPause() {
        mouseButtons.clear()
        emit(10, code = -1)
        if (::textEditor.isInitialized) hideEditor()
        super.onPause()
    }
    override fun onDestroy() {
        if (::storage.isInitialized) storage.close()
        inputManager.unregisterInputDeviceListener(this)
        if (Build.VERSION.SDK_INT >= 29) thermalListener?.let {
            (getSystemService(Context.POWER_SERVICE) as PowerManager).removeThermalStatusListener(it)
        }
        super.onDestroy()
    }
    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemUi()
        else emit(10, code = -1)
    }
    private fun hideSystemUi() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        controller.hide(WindowInsetsCompat.Type.systemBars())
    }
}
