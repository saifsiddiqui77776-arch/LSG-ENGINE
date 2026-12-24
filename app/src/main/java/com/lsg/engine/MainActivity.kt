package com.lsg.engine

import android.app.Activity
import android.os.Bundle
import android.view.Gravity
import android.view.ViewGroup
import android.widget.TextView

/** Minimal Android shell. Engine/editor functionality is not implemented in Step 3. */
class MainActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val message = TextView(this).apply {
            text = "LSG ENGINE\nEditor: Not implemented"
            gravity = Gravity.CENTER
            textSize = 20f
            setTextColor(0xFFE6E6E6.toInt())
            setBackgroundColor(0xFF17191D.toInt())
        }
        setContentView(
            message,
            ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT,
            ),
        )
    }
}
