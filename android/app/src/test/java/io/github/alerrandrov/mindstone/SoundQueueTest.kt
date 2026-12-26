package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** How much sound is written ahead, in frames at 48000 Hz. */
class SoundQueueTest {
    /** Breaks until an output that needs [need] frames ahead plays without stopping. */
    private fun breaks(queue: SoundQueue, need: Int): Int {
        var n = 0
        while (queue.size < need && n < 100) {
            queue.broke()
            n++
        }
        return n
    }

    @Test
    fun startsShort() {
        assertEquals("20 ms at least", 960, SoundQueue(turn = 192, rate = 48000, room = 20000).size)
        assertEquals("two turns of a slower device", 2176, SoundQueue(turn = 1088, rate = 48000, room = 20000).size)
        assertEquals("never over the room", 800, SoundQueue(turn = 1088, rate = 48000, room = 800).size)
    }

    /** Wireless headphones take 40 ms at a time, whatever Android says of the speaker. */
    @Test
    fun headphonesGetEnoughAfterFewBreaksAndNotMuchMore() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 20000)
        val need = 2 * 48000 * 40 / 1000
        val n = breaks(queue, need)
        assertTrue("the sound broke $n times", n <= 4)
        assertTrue("${queue.size} frames", queue.size <= need * 3 / 2)
    }

    @Test
    fun growsNoLargerThanTheRoom() {
        val queue = SoundQueue(turn = 192, rate = 48000, room = 3000)
        repeat(50) { queue.broke() }
        assertEquals(3000, queue.size)
    }
}
