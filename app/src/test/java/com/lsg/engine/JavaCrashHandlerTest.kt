package com.lsg.engine

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [28, 35])
class JavaCrashHandlerTest {
    @get:Rule val temporaryFolder = TemporaryFolder()

    @Test
    fun formatIncludesThreadExceptionAndStackTrace() {
        val error = IllegalStateException("boom")
        val text = JavaCrashHandler.format(Thread.currentThread(), error)
        assertTrue(text.contains("LSG ENGINE JAVA CRASH"))
        assertTrue(text.contains("thread="))
        assertTrue(text.contains("java.lang.IllegalStateException: boom"))
        assertTrue(text.contains("at com.lsg.engine.JavaCrashHandlerTest"))
    }

    @Test
    fun writeCreatesBoundedReportAndReportPreviousRenamesIt() {
        val root = temporaryFolder.newFolder("files")
        val file = JavaCrashHandler.writeCrash(root, "report body\n")
        assertEquals("java-crash.txt", file.name)
        assertEquals("report body\n", file.readText())

        var logged = ""
        val text = JavaCrashHandler.reportPrevious(root) { logged = it }
        assertEquals("report body\n", text)
        assertTrue(logged.contains("Previous Java crash"))
        assertFalse(file.exists())
        assertTrue(File(root, "crash/java-crash-reported.txt").isFile)
        assertNull(JavaCrashHandler.reportPrevious(root) { })
    }
}
