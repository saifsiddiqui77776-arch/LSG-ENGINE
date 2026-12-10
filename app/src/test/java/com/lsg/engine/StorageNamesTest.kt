package com.lsg.engine

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.nio.file.Files

class StorageNamesTest {
    @Test fun sanitizeDropsFoldersAndUnsafeCharacters() {
        assertEquals("passwd", StorageNames.sanitize("../../etc/passwd"))
        assertEquals("notes_1.txt", StorageNames.sanitize("folder\\notes:1.txt"))
        assertEquals("photo.jpg", StorageNames.sanitize("photo.jpg"))
        assertEquals("हिन्दी.txt", StorageNames.sanitize("हिन्दी.txt"))
    }

    @Test fun sanitizeHandlesEmptyAndDotOnlyNames() {
        assertEquals("document", StorageNames.sanitize(null))
        assertEquals("document", StorageNames.sanitize(""))
        assertEquals("document", StorageNames.sanitize("..."))
        assertEquals("document", StorageNames.sanitize("   "))
    }

    @Test fun sanitizeBoundsNameLength() {
        val name = StorageNames.sanitize("a".repeat(500) + ".txt")
        assertEquals(96, name.length)
        assertTrue(name.isNotEmpty())
    }

    @Test fun uniqueFileAddsNumericSuffixBeforeExtension() {
        val directory = Files.createTempDirectory("lsg-storage").toFile()
        try {
            val first = StorageNames.uniqueFile(directory, "level.json")
            assertEquals("level.json", first.name)
            assertTrue(first.createNewFile())
            val second = StorageNames.uniqueFile(directory, "level.json")
            assertEquals("level_1.json", second.name)
            assertTrue(second.createNewFile())
            assertEquals("level_2.json", StorageNames.uniqueFile(directory, "level.json").name)
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test fun mimeTypeRecognizesTextAndFallsBack() {
        assertEquals("text/plain", StorageNames.mimeType("notes.txt"))
        assertEquals("text/plain", StorageNames.mimeType("LOG.LOG"))
        assertEquals("application/octet-stream", StorageNames.mimeType("model.glb"))
        assertFalse(StorageNames.mimeType("archive.zip") == "text/plain")
    }
}
