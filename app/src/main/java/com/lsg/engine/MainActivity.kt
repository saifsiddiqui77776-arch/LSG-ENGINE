package com.lsg.engine

import android.app.Activity
import android.os.Bundle
import android.view.KeyEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.TextView

/** Thin Android lifecycle/input/surface adapter; engine logic remains native. */
class MainActivity : Activity(), SurfaceHolder.Callback {
    private external fun nativeSetStorageDirectory(path: String)
    private external fun nativeLifecycle(state: Int)
    private external fun nativeSurface(surface: Surface?)
    private external fun nativePointer(action: Int, x: Int, y: Int, pressure: Float)
    private external fun nativeKey(keyCode: Int, down: Boolean)

    private lateinit var surfaceView: SurfaceView
    private var surfaceReady = false

    companion object {
        init { System.loadLibrary("lsg_android") }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        nativeSetStorageDirectory(filesDir.absolutePath)
        surfaceView = SurfaceView(this).apply {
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
        val label = TextView(this).apply {
            text = "LSG ENGINE\nEditor: Not implemented"
            textSize = 18f
            setTextColor(0xFFE6E6E6.toInt())
            setBackgroundColor(0xCC17191D.toInt())
            setPadding(16, 12, 16, 12)
        }
        setContentView(FrameLayout(this).apply {
            addView(surfaceView, FrameLayout.LayoutParams(-1, -1))
            addView(label, FrameLayout.LayoutParams(-2, -2))
        }, ViewGroup.LayoutParams(-1, -1))
    }

    override fun onResume() { super.onResume(); nativeLifecycle(0) }
    override fun onPause() { nativeLifecycle(1); super.onPause() }
    override fun onStop() { nativeLifecycle(2); super.onStop() }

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
