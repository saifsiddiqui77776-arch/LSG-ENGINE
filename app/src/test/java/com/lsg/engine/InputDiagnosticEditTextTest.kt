package com.lsg.engine

import android.app.Activity
import android.view.KeyEvent
import android.view.inputmethod.EditorInfo
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [28, 35])
class InputDiagnosticEditTextTest {
    private fun withEditor(block: (InputDiagnosticEditText) -> Unit) {
        val controller = Robolectric.buildActivity(Activity::class.java).setup()
        try {
            val editor = InputDiagnosticEditText(controller.get())
            controller.get().setContentView(editor)
            editor.requestFocus()
            block(editor)
        } finally {
            controller.pause().stop().destroy()
        }
    }

    @Test fun softKeyboardDelDeletesLatinHindiAndWholeEmoji() = withEditor { editor ->
        val connection = editor.onCreateInputConnection(EditorInfo())!!
        var snapshots = 0
        editor.onSnapshot = { snapshots++ }
        for (suffix in listOf("x", "ह", "😀")) {
            editor.setText("A$suffix")
            editor.setSelection(editor.length())
            connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL))
            connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_DEL))
            assertEquals("DEL must delete $suffix without leaving surrogate halves", "A", editor.text.toString())
            assertEquals(1, editor.selectionStart)
        }
        assertTrue(snapshots > 0)
    }

    @Test fun delRemovesSelectionAndDoesNotDeleteTwiceOnKeyUp() = withEditor { editor ->
        val connection = editor.onCreateInputConnection(EditorInfo())!!
        editor.setText("Aहिन्दी😀B")
        editor.setSelection(1, editor.length() - 1)
        connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL))
        assertEquals("AB", editor.text.toString())
        connection.sendKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_DEL))
        assertEquals("AB", editor.text.toString())
    }

    @Test fun inputConnectionDeletionAndCompositionUseRealEditable() = withEditor { editor ->
        val connection = editor.onCreateInputConnection(EditorInfo())!!
        connection.commitText("A😀", 1)
        assertTrue(connection.deleteSurroundingTextInCodePoints(1, 0))
        assertEquals("A", editor.text.toString())
        connection.setComposingText("हिन्दी", 1)
        assertEquals("Aहिन्दी", editor.text.toString())
        connection.finishComposingText()
        connection.deleteSurroundingText(1, 0)
        assertEquals("Aहिन्द", editor.text.toString())
    }

    @Test fun focusedHardwareDeleteAlsoReachesEditable() = withEditor { editor ->
        editor.setText("A😀")
        editor.setSelection(editor.length())
        editor.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL))
        editor.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_DEL))
        assertEquals("A", editor.text.toString())
    }

    @Test fun singleLineSetupDoesNotPublishBeforeOwnerAssignment() {
        val controller = Robolectric.buildActivity(Activity::class.java).setup()
        try {
            lateinit var editor: InputDiagnosticEditText
            var snapshot = ""
            editor = InputDiagnosticEditText(controller.get()).apply {
                configureEditor(true, { snapshot = editor.text.toString() }, {})
            }
            assertEquals("configuration must not publish half-constructed owner", "", snapshot)
            controller.get().setContentView(editor)
            editor.setText("PHASE 8")
            assertEquals("PHASE 8", snapshot)
            val info = EditorInfo()
            assertNotNull(editor.onCreateInputConnection(info))
            assertEquals(EditorInfo.IME_ACTION_DONE, info.imeOptions and EditorInfo.IME_MASK_ACTION)
        } finally {
            controller.pause().stop().destroy()
        }
    }

    @Test fun singleLineImeActionCommitsCurrentSnapshot() = withEditor { editor ->
        var committed = ""
        editor.configureEditor(true, {}, { committed = editor.text.toString() })
        editor.setText("हिन्दी😀")
        editor.onEditorAction(EditorInfo.IME_ACTION_DONE)
        assertEquals("हिन्दी😀", committed)
    }
}
