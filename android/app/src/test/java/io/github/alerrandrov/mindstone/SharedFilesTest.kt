package io.github.alerrandrov.mindstone

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class SharedFilesTest {
    @Test
    fun knowsWhenTheyAreMentioned() {
        for (text in listOf("/sdcard", "ls /sdcard/Download", "cat \"/storage/emulated/0/a b\"", "--files=/sdcard", "/mnt/sdcard", "cd '/sdcard'")) {
            assertTrue(text, SharedFiles.mentioned(text))
        }
        for (text in listOf("", "ls", "storage/a", "/data/data/x/files/storage/b", "~/sdcard", "/sdcards", "mindstone storage")) {
            assertFalse(text, SharedFiles.mentioned(text))
        }
    }
}
