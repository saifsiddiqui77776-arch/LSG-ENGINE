package com.lsg.engine

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.net.Uri
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.io.OutputStream
import java.util.concurrent.Executor

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [28, 35])
class StorageBridgeTest {
    private class FakeContent : StorageContent {
        var input: InputStream? = null
        var output: ByteArrayOutputStream? = null
        var displayName: String? = null

        override fun openInput(uri: Uri): InputStream? = input
        override fun openOutput(uri: Uri): OutputStream? = output
        override fun displayName(uri: Uri): String? = displayName
    }

    private lateinit var controller: org.robolectric.android.controller.ActivityController<Activity>
    private lateinit var activity: Activity
    private lateinit var content: FakeContent
    private lateinit var results: MutableList<StorageResult>
    private lateinit var bridge: StorageBridge

    @Before
    fun setUp() {
        controller = Robolectric.buildActivity(Activity::class.java).setup()
        activity = controller.get()
        content = FakeContent()
        results = mutableListOf()
        bridge = StorageBridge(
            activity, content, Executor { command -> command.run() }, 1024
        ) { result -> results += result }
    }

    @After
    fun tearDown() {
        bridge.close()
        controller.pause().stop().destroy()
    }

    private fun resultIntent(uri: String) = Intent().setData(Uri.parse(uri))

    @Test
    fun importCopiesPickedDocumentIntoAppPrivateFolder() {
        content.displayName = "../../evil.txt"
        content.input = ByteArrayInputStream("hello".toByteArray())

        assertTrue(bridge.request(StorageBridge.KindImport))
        val launched = shadowOf(activity).nextStartedActivityForResult.intent
        assertEquals(Intent.ACTION_OPEN_DOCUMENT, launched.action)
        assertEquals("*/*", launched.type)

        assertTrue(bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_OK,
            resultIntent("content://provider/document/1")))
        val result = results.single()
        assertTrue(result.error, result.ok)
        assertEquals("evil.txt", result.name)
        assertEquals(5L, result.bytes)
        assertTrue(result.path.startsWith(activity.filesDir.absolutePath))
        assertEquals("hello", File(result.path).readText())
    }

    @Test
    fun secondImportOfSameNameGetsUniqueFile() {
        content.input = ByteArrayInputStream("a".toByteArray())
        content.displayName = "notes.txt"
        bridge.request(StorageBridge.KindImport)
        bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_OK,
            resultIntent("content://provider/1"))
        // Each picker opens the provider again; the fake needs a fresh stream too.
        content.input = ByteArrayInputStream("a".toByteArray())
        bridge.request(StorageBridge.KindImport)
        bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_OK,
            resultIntent("content://provider/2"))

        assertEquals(listOf("notes.txt", "notes_1.txt"), results.map { it.name })
        assertEquals("a", File(results[1].path).readText())
    }

    @Test
    fun importLimitRemovesPartialFile() {
        bridge.close()
        bridge = StorageBridge(activity, content, Executor { it.run() }, 4) { results += it }
        content.input = ByteArrayInputStream("toolong".toByteArray())
        content.displayName = "big.txt"

        bridge.request(StorageBridge.KindImport)
        bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_OK,
            resultIntent("content://provider/big"))
        val result = results.single()
        assertFalse(result.ok)
        assertTrue(result.error.contains("exceeds"))
        assertFalse(File(activity.filesDir, "imported/big.txt").exists())
    }

    @Test
    fun exportStreamsSourceIntoCreatedDocument() {
        val source = File(activity.cacheDir, "out.txt").apply { writeText("payload") }
        content.output = ByteArrayOutputStream()

        assertTrue(bridge.request(StorageBridge.KindExport, source, "out.txt"))
        val launched = shadowOf(activity).nextStartedActivityForResult.intent
        assertEquals(Intent.ACTION_CREATE_DOCUMENT, launched.action)
        assertEquals("out.txt", launched.getStringExtra(Intent.EXTRA_TITLE))
        assertEquals("text/plain", launched.type)

        assertTrue(bridge.onActivityResult(StorageBridge.RequestExport, Activity.RESULT_OK,
            resultIntent("content://provider/created")))
        assertEquals("payload", content.output!!.toString("UTF-8"))
        assertTrue(results.single().ok)
        assertEquals(7L, results.single().bytes)
    }

    @Test
    fun exportWithoutSourceFailsWithoutLaunchingAndCancelIsReported() {
        assertTrue(bridge.request(StorageBridge.KindExport, null, "out.txt"))
        bridge.onActivityResult(StorageBridge.RequestExport, Activity.RESULT_OK,
            resultIntent("content://provider/created"))
        assertFalse(results.single().ok)

        assertTrue(bridge.request(StorageBridge.KindImport))
        assertTrue(bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_CANCELED,
            null))
        assertEquals("cancelled", results.last().error)
    }

    @Test
    fun treeGrantIsPersistedAndReported() {
        content.displayName = "Documents"
        assertTrue(bridge.request(StorageBridge.KindTree))
        val launched = shadowOf(activity).nextStartedActivityForResult.intent
        assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE, launched.action)

        assertTrue(bridge.onActivityResult(StorageBridge.RequestTree, Activity.RESULT_OK,
            resultIntent("content://provider/tree/root")))
        val result = results.single()
        assertTrue(result.ok)
        assertEquals("Documents", result.name)
        assertEquals("content://provider/tree/root", bridge.treeUri()!!.toString())
        assertEquals("Documents", bridge.treeName())
        assertEquals("content://provider/tree/root",
            activity.getSharedPreferences("lsg_storage", Context.MODE_PRIVATE)
                .getString("tree_uri", null))
    }

    @Test
    fun busyBridgeRejectsSecondPickerAndUnknownRequestIsIgnored() {
        assertTrue(bridge.request(StorageBridge.KindImport))
        assertFalse(bridge.request(StorageBridge.KindTree))
        assertFalse(bridge.onActivityResult(StorageBridge.RequestTree, Activity.RESULT_OK,
            resultIntent("content://provider/tree")))
        assertTrue(results.isEmpty())
    }

    @Test
    fun outOfOrderAndUnknownResultsAreIgnored() {
        assertFalse(bridge.onActivityResult(StorageBridge.RequestImport, Activity.RESULT_OK, null))
        assertTrue(bridge.request(StorageBridge.KindImport))
        assertFalse(bridge.onActivityResult(StorageBridge.RequestTree, Activity.RESULT_OK,
            resultIntent("content://provider/tree")))
        assertTrue(results.isEmpty())
    }
}
