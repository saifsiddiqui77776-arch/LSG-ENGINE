package com.lsg.engine

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.TextView

/** Thin Android lifecycle/input/surface adapter; engine logic remains native. */
class MainActivity : Activity(), SurfaceHolder.Callback {
    private external fun nativeSetStorageDirectory(path: String)
    private external fun nativeSetDisplayDensity(density: Float)
    private external fun nativeLifecycle(state: Int)
    private external fun nativeSurface(surface: Surface?)
    private external fun nativePointer(action: Int, x: Int, y: Int, pressure: Float)
    private external fun nativeKey(keyCode: Int, down: Boolean)
    private external fun nativeUiStatus(): String

    private lateinit var surfaceView: SurfaceView
    private lateinit var statusView: TextView
    private var surfaceReady = false
    private val statusHandler = Handler(Looper.getMainLooper())
    private val statusPoll = object : Runnable {
        override fun run() {
            updateStatusOverlay()
            statusHandler.postDelayed(this, 250L)
        }
    }

    companion object {
        init { System.loadLibrary("lsg_android") }
    }

    private fun updateStatusOverlay() {
        val status = try {
            nativeUiStatus()
        } catch (_: Throwable) {
            "ERROR: native status unavailable"
        }
        if (status.startsWith("READY")) {
            statusView.visibility = View.GONE
        } else {
            statusView.text = "LSG ENGINE UI diagnostics\n" + status
            statusView.visibility = View.VISIBLE
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        nativeSetStorageDirectory(filesDir.absolutePath)
        nativeSetDisplayDensity(resources.displayMetrics.density)
        surfaceView = SurfaceView(this).apply {
            setBackgroundColor(0xFF0E1014.toInt())
            holder.addCallback(this@MainActivity)
            setOnTouchListener { _, event ->
                val index = event.actionIndex
                nativePointer(event.actionMasked, event.getX(index).toInt(),
                    event.getY(index).toInt(), event.getPressure(index))
                true
            }
            isFocusableInTouchMode = true
            requestFocus()
        }
        val density = resources.displayMetrics.density
        val padding = (12f * density).toInt()
        statusView = TextView(this).apply {
            setTextColor(Color.WHITE)
            setBackgroundColor(0xEE101318.toInt())
            typeface = Typeface.MONOSPACE
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            setPadding(padding, padding, padding, padding)
            setLineSpacing(0f, 1.15f)
            isClickable = false
            isFocusable = false
            text = "LSG ENGINE UI diagnostics\nSTARTING"
        }
        val overlayParams = FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.START
        ).apply {
            setMargins((16f * density).toInt(), (48f * density).toInt(),
                (16f * density).toInt(), 0)
        }
        val root = FrameLayout(this).apply {
            setBackgroundColor(0xFF0E1014.toInt())
            addView(surfaceView, FrameLayout.LayoutParams(-1, -1))
            addView(statusView, overlayParams)
        }
        setContentView(root)
    }

    override fun onResume() {
        super.onResume()
        nativeLifecycle(0)
        statusHandler.removeCallbacks(statusPoll)
        statusHandler.post(statusPoll)
    }

    override fun onPause() {
        statusHandler.removeCallbacks(statusPoll)
        nativeLifecycle(1)
        super.onPause()
    }

    override fun onStop() {
        nativeLifecycle(2)
        super.onStop()
    }

    override fun onDestroy() {
        statusHandler.removeCallbacks(statusPoll)
        super.onDestroy()
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        surfaceReady = true
        nativeSurface(holder.surface)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        if (surfaceReady) nativeSurface(holder.surface)
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        surfaceReady = false
        nativeSurface(null)
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN || event.action == KeyEvent.ACTION_UP) {
            nativeKey(event.keyCode, event.action == KeyEvent.ACTION_DOWN)
        }
        return super.dispatchKeyEvent(event)
    }
}
