package io.github.alerrandrov.mindstone

/**
 * How many frames of sound to keep written ahead: a new sound waits for all of
 * them. [turn] is what the device takes at a time and [room] the most there is.
 */
class SoundQueue(private val turn: Int, rate: Int, private val room: Int) {
    var size = minOf(maxOf(2 * turn, rate / 50), room)
        private set

    /** The sound broke: this output, headphones perhaps, needs more ahead. */
    fun broke() {
        size = minOf(maxOf(size + turn, size + size / 2), room)
    }
}
