package com.lsg.engine

import android.content.Context
import android.util.Log
import java.io.File
import java.io.PrintWriter
import java.io.StringWriter
import java.time.Instant

/** Writes Java exceptions below files/crash and reports the previous one on startup. */
object JavaCrashHandler {
    const val FileName = "java-crash.txt"
    const val ReportedFileName = "java-crash-reported.txt"
    private const val Tag = "LSG"

    @Volatile private var installed = false

    fun install(context: Context) {
        if (installed) return
        installed = true
        val filesDir = context.applicationContext.filesDir
        val previous = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            try {
                writeCrash(filesDir, format(thread, error))
            } catch (_: Throwable) {
                // A crash handler must never mask the original exception.
            }
            previous?.uncaughtException(thread, error)
        }
    }

    fun format(thread: Thread, error: Throwable): String {
        val text = StringWriter()
        PrintWriter(text).use { writer ->
            writer.println("LSG ENGINE JAVA CRASH")
            writer.println("time=${Instant.now()}")
            writer.println("thread=${thread.name} id=${thread.id}")
            error.printStackTrace(writer)
        }
        return text.toString()
    }

    fun writeCrash(filesDir: File, text: String): File {
        val directory = File(filesDir, "crash")
        if (!directory.isDirectory && !directory.mkdirs())
            throw IllegalStateException("cannot create crash folder")
        val file = File(directory, FileName)
        file.writeText(text)
        return file
    }

    /** Logs a report from the previous process and keeps it as *-reported.txt. */
    fun reportPrevious(filesDir: File, logger: (String) -> Unit = { Log.e(Tag, it) }): String? {
        val file = File(File(filesDir, "crash"), FileName)
        if (!file.isFile) return null
        val text = runCatching { file.readText() }.getOrNull() ?: return null
        logger("Previous Java crash:\n$text")
        val reported = File(file.parentFile, ReportedFileName)
        if (!file.renameTo(reported)) file.delete()
        return text
    }
}
