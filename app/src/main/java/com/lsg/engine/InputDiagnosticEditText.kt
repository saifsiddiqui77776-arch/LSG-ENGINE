package com.lsg.engine

import android.content.Context
import android.util.Log
import android.view.KeyEvent
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.widget.EditText

/** Keeps IME edits on Android's Unicode-aware Editable/InputConnection path. */
class InputDiagnosticEditText(context: Context) : EditText(context) {
    var onSnapshot: () -> Unit = {}

    override fun onSelectionChanged(selStart: Int, selEnd: Int) {
        super.onSelectionChanged(selStart, selEnd)
        // EditText's constructor can call this before Kotlin fields initialize.
        if (isAttachedToWindow) onSnapshot()
    }

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? {
        val base = super.onCreateInputConnection(outAttrs) ?: return null
        return object : InputConnectionWrapper(base, false) {
            override fun sendKeyEvent(event: KeyEvent): Boolean {
                // Soft keyboards may send DEL instead of deleteSurroundingText.
                // Bypass GameActivity.dispatchKeyEvent, which owns native keys.
                val result = this@InputDiagnosticEditText.dispatchKeyEvent(event)
                onSnapshot()
                return result
            }
            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
                val result = super.deleteSurroundingText(beforeLength, afterLength)
                onSnapshot()
                return result
            }
            override fun deleteSurroundingTextInCodePoints(beforeLength: Int, afterLength: Int): Boolean {
                val result = super.deleteSurroundingTextInCodePoints(beforeLength, afterLength)
                onSnapshot()
                return result
            }
            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean {
                val result = super.setComposingText(text, newCursorPosition)
                onSnapshot()
                return result
            }
            override fun setComposingRegion(start: Int, end: Int): Boolean {
                val result = super.setComposingRegion(start, end)
                onSnapshot()
                return result
            }
            override fun finishComposingText(): Boolean {
                if (BuildConfig.DEBUG) Log.d("LSG", "finishComposingText", Throwable())
                val result = super.finishComposingText()
                onSnapshot()
                return result
            }
            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean {
                val result = super.commitText(text, newCursorPosition)
                onSnapshot()
                return result
            }
        }
    }
}
