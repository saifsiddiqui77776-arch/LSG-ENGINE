package com.lsg.engine

import android.app.Activity
import android.content.ContentResolver
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.OpenableColumns
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.util.concurrent.Executor
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

/** One picker outcome, mirrored into the native game-thread queue. */
data class StorageResult(
    val requestId: Int,
    val kind: Int,
    val ok: Boolean,
    val uri: String = "",
    val name: String = "",
    val path: String = "",
    val bytes: Long = 0,
    val error: String = ""
)

/** Seam for tests and for providers without the normal resolver behavior. */
interface StorageContent {
    fun openInput(uri: Uri): InputStream?
    fun openOutput(uri: Uri): OutputStream?
    fun displayName(uri: Uri): String?
}

class ResolverStorageContent(private val resolver: ContentResolver) : StorageContent {
    override fun openInput(uri: Uri): InputStream? =
        try {
            resolver.openInputStream(uri)
        } catch (_: Exception) {
            null
        }

    override fun openOutput(uri: Uri): OutputStream? =
        try {
            resolver.openOutputStream(uri)
        } catch (_: Exception) {
            null
        }

    override fun displayName(uri: Uri): String? =
        try {
            resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst() && cursor.columnCount > 0) cursor.getString(0) else null
            }
        } catch (_: Exception) {
            null
        }
}

/**
 * Storage Access Framework bridge. Import copies a picked document into the
 * app-private imported folder so native code owns a real path; export streams a
 * source file into a document created by the picker; tree persists the granted
 * folder for later engine use. All copies run off the UI thread.
 */
class StorageBridge(
    private val activity: Activity,
    private val content: StorageContent = ResolverStorageContent(activity.contentResolver),
    private val executor: Executor = Executors.newSingleThreadExecutor(),
    private val maximumImportBytes: Long = MaxImportBytes,
    private val sink: (StorageResult) -> Unit
) {
    companion object {
        const val KindImport = 0
        const val KindExport = 1
        const val KindTree = 2

        const val RequestImport = 4201
        const val RequestExport = 4202
        const val RequestTree = 4203

        const val MaxImportBytes = 64L * 1024 * 1024
        private const val Preferences = "lsg_storage"
        private const val TreeUriKey = "tree_uri"
        private const val TreeNameKey = "tree_name"
        private const val CopyBuffer = 64 * 1024
    }

    private data class Pending(val id: Int, val kind: Int, val source: File?)

    private var nextRequestId = 1
    private var pending: Pending? = null

    fun request(kind: Int, source: File? = null, suggestedName: String = "lsg-export.txt"): Boolean {
        if (pending != null) return false
        val intent = when (kind) {
            KindImport -> Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*")
            KindExport -> Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(StorageNames.mimeType(suggestedName))
                .putExtra(Intent.EXTRA_TITLE, suggestedName)
            KindTree -> Intent(Intent.ACTION_OPEN_DOCUMENT_TREE)
            else -> return false
        }
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
        if (kind == KindTree) intent.addFlags(Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)

        val id = nextRequestId++
        pending = Pending(id, kind, source)
        return try {
            activity.startActivityForResult(intent, requestCode(kind))
            true
        } catch (error: Exception) {
            pending = null
            sink(StorageResult(id, kind, false, error = describe(error)))
            false
        }
    }

    /** Returns true when this result belongs to a picker launched by the bridge. */
    fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?): Boolean {
        val request = pending ?: return false
        if (requestCode != requestCode(request.kind)) return false
        pending = null

        val uri = data?.data
        if (resultCode != Activity.RESULT_OK || uri == null) {
            sink(StorageResult(request.id, request.kind, false, error = "cancelled"))
            return true
        }
        executor.execute {
            when (request.kind) {
                KindImport -> importDocument(uri, request)
                KindExport -> exportDocument(uri, request)
                KindTree -> grantTree(uri, request, data?.flags ?: 0)
                else -> Unit
            }
        }
        return true
    }

    fun treeUri(): Uri? =
        activity.getSharedPreferences(Preferences, Context.MODE_PRIVATE)
            .getString(TreeUriKey, null)
            ?.let { stored -> runCatching { Uri.parse(stored) }.getOrNull() }

    fun treeName(): String =
        activity.getSharedPreferences(Preferences, Context.MODE_PRIVATE)
            .getString(TreeNameKey, "").orEmpty()

    fun close() {
        (executor as? ExecutorService)?.shutdown()
    }

    private fun importDocument(uri: Uri, request: Pending) {
        val displayName = content.displayName(uri) ?: uri.lastPathSegment
        val directory = File(activity.filesDir, "imported")
        if (!directory.isDirectory && !directory.mkdirs()) {
            sink(StorageResult(request.id, request.kind, false, error = "cannot create imported folder"))
            return
        }
        val target = StorageNames.uniqueFile(directory, StorageNames.sanitize(displayName))
        var copied = 0L
        try {
            val input = content.openInput(uri) ?: throw IOException("cannot open document")
            input.use { source ->
                target.outputStream().buffered().use { destination ->
                    val buffer = ByteArray(CopyBuffer)
                    while (true) {
                        val read = source.read(buffer)
                        if (read < 0) break
                        copied += read
                        if (copied > maximumImportBytes)
                            throw IOException("document exceeds $maximumImportBytes bytes")
                        destination.write(buffer, 0, read)
                    }
                }
            }
            sink(
                StorageResult(
                    request.id, request.kind, true, uri.toString(), target.name, target.absolutePath,
                    copied
                )
            )
        } catch (error: Exception) {
            target.delete()
            sink(StorageResult(request.id, request.kind, false, error = describe(error)))
        }
    }

    private fun exportDocument(uri: Uri, request: Pending) {
        val source = request.source
        if (source == null || !source.isFile) {
            sink(StorageResult(request.id, request.kind, false, error = "export source is missing"))
            return
        }
        var copied = 0L
        try {
            val output = content.openOutput(uri) ?: throw IOException("cannot create document")
            output.use { destination ->
                source.inputStream().buffered().use { input ->
                    val buffer = ByteArray(CopyBuffer)
                    while (true) {
                        val read = input.read(buffer)
                        if (read < 0) break
                        copied += read
                        destination.write(buffer, 0, read)
                    }
                }
            }
            sink(
                StorageResult(
                    request.id, request.kind, true, uri.toString(), source.name, "", copied
                )
            )
        } catch (error: Exception) {
            sink(StorageResult(request.id, request.kind, false, error = describe(error)))
        }
    }

    private fun grantTree(uri: Uri, request: Pending, flags: Int) {
        val grants = flags and
            (Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
        if (grants != 0) {
            try {
                activity.contentResolver.takePersistableUriPermission(uri, grants)
            } catch (_: RuntimeException) {
                // Some providers grant only for this session; the URI is still reported.
            }
        }
        val name = content.displayName(uri) ?: uri.lastPathSegment.orEmpty()
        activity.getSharedPreferences(Preferences, Context.MODE_PRIVATE).edit()
            .putString(TreeUriKey, uri.toString())
            .putString(TreeNameKey, name)
            .apply()
        sink(StorageResult(request.id, request.kind, true, uri.toString(), name))
    }

    private fun requestCode(kind: Int): Int = when (kind) {
        KindImport -> RequestImport
        KindExport -> RequestExport
        KindTree -> RequestTree
        else -> 0
    }

    private fun describe(error: Exception): String =
        error.message?.takeIf { it.isNotBlank() } ?: error.javaClass.simpleName
}
