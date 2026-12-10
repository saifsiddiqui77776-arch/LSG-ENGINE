package com.lsg.engine

import java.io.File

/** Pure helpers for names that arrive from the system document picker. */
object StorageNames {
    private const val MaxNameLength = 96
    private const val MaxUniqueAttempts = 9999

    /** Keeps one safe file name: no folders, no leading dots, no separators. */
    fun sanitize(raw: String?): String {
        val base = (raw ?: "document")
            .substringAfterLast('/')
            .substringAfterLast('\\')
        val cleaned = buildString {
            for (character in base) {
                append(if (isSafe(character)) character else '_')
            }
        }
        val trimmed = cleaned.trim().trim('.').trim()
        if (trimmed.isEmpty()) return "document"
        if (trimmed.length <= MaxNameLength) return trimmed
        // Truncate by code points so an emoji file name never ends in half a surrogate pair.
        val bounded = StringBuilder()
        var index = 0
        while (index < trimmed.length) {
            val codePoint = trimmed.codePointAt(index)
            val character = String(Character.toChars(codePoint))
            if (bounded.length + character.length > MaxNameLength) break
            bounded.append(character)
            index += Character.charCount(codePoint)
        }
        return bounded.toString().ifEmpty { "document" }
    }

    /** Returns a file below directory whose name collides with nothing existing. */
    fun uniqueFile(directory: File, name: String): File {
        val safe = sanitize(name)
        val candidate = File(directory, safe)
        if (!candidate.exists()) return candidate

        val dot = safe.lastIndexOf('.')
        val stem = if (dot > 0) safe.substring(0, dot) else safe
        val extension = if (dot > 0) safe.substring(dot) else ""
        for (attempt in 1..MaxUniqueAttempts) {
            val next = File(directory, "${stem}_$attempt$extension")
            if (!next.exists()) return next
        }
        return File(directory, "${stem}_${System.nanoTime()}$extension")
    }

    /** Text is the only export format for now; compileSdk 35 has no file extension helper. */
    fun mimeType(name: String): String =
        if (name.endsWith(".txt", ignoreCase = true) || name.endsWith(".log", ignoreCase = true))
            "text/plain" else "application/octet-stream"

    /** Letters, combining marks (Hindi matras), digits, spaces and the harmless ASCII set. */
    private fun isSafe(character: Char): Boolean {
        if (character == '.' || character == '_' || character == '-' || character == ' ') return true
        if (character.isLetterOrDigit()) return true
        return when (Character.getType(character)) {
            Character.NON_SPACING_MARK.toInt(),
            Character.COMBINING_SPACING_MARK.toInt(),
            Character.ENCLOSING_MARK.toInt() -> true
            else -> false
        }
    }
}
