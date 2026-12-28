package io.github.alerrandrov.mindstone

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioTimestamp
import android.media.AudioTrack
import android.os.Build
import android.util.Log

/**
 * Plays what the game's scripts play (SPEC 14.3). Its thread pulls the mixed
 * sound from the engine, so the engine must outlive it: see [close].
 *
 * A new sound waits for all that was written before it, and with music on
 * there is always something. So little is written ahead, and only as much more
 * as this device proves to need. The size that Android suggests is no good for
 * that: it grows with the delay of the output, which headphones have plenty of.
 */
class GameSound(private val handle: Long, private val manager: AudioManager) {
    private var thread: Thread? = null
    private var paused = false
    @Volatile private var running = false
    @Volatile private var failed = false

    /** The longest that a sound had to wait for the ones before it, in ms, once the output got going. */
    @Volatile var delay = 0
        private set

    // The last output, for the IDE's console: its rate (0 before any), what is written ahead and
    // what Android says a sound takes to be heard, both in ms, how many times it broke, and
    // whether Android gave it the fast path, which wireless headphones need to answer fast too.
    @Volatile var rate = 0
        private set
    @Volatile var ahead = 0
        private set
    @Volatile var total = 0
        private set
    @Volatile var breaks = 0
        private set
    @Volatile var fast = false
        private set

    /** Called from the game thread after each step: opens the output once something plays. */
    @Synchronized
    fun update() {
        if (thread?.isAlive == true || paused || failed || !NativeEngine.audioUsed(handle)) return
        NativeEngine.setAudioOutput(handle, NativeEngine.AUDIO_ON)
        running = true
        thread = Thread({ run() }, THREAD).apply { start() }
    }

    /** Stops the sound where it is; false if the thread did not finish in time. */
    @Synchronized
    fun pause(): Boolean {
        paused = true
        running = false
        val t = thread ?: return true
        t.join(1000)
        if (t.isAlive) return false
        thread = null
        return true
    }

    @Synchronized
    fun resume() {
        paused = false
    }

    /** False if the thread may still use the engine, which must then be left alone. */
    fun close(): Boolean = pause()

    private fun run() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO)
        while (running) {
            // Lost with the device it was playing on: opened again on the next turn.
            if (!playUntilStopped()) {
                failed = true
                NativeEngine.setAudioOutput(handle, NativeEngine.AUDIO_NONE)  // the game goes on, silent
                return
            }
        }
    }

    /** False if the output did not open or took no sound at all. */
    private fun playUntilStopped(): Boolean {
        // Only at the device's own rate does Android give the shortest way to the speaker.
        val rate = nativeRate()
        val least = AudioTrack.getMinBufferSize(rate, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT)
        if (least <= 0) return false
        val track = try {
            AudioTrack.Builder()
                .setAudioAttributes(
                    AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .apply { if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) oldLowLatency() }
                        .build(),
                )
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setSampleRate(rate)
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                        .build(),
                )
                .setBufferSizeInBytes(2 * least)  // room to grow; see below
                .apply {
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                        setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
                    }
                }
                .build()
        } catch (e: RuntimeException) {  // no output, or too many open
            return false
        }
        var wrote = false
        try {
            val turn = manager.getProperty(AudioManager.PROPERTY_OUTPUT_FRAMES_PER_BUFFER)?.toIntOrNull()?.takeIf { it > 0 } ?: 256
            val queue = SoundQueue(turn, rate, track.bufferCapacityInFrames)
            track.setBufferSizeInFrames(queue.size)
            track.play()
            val piece = ShortArray(2 * 256)
            var written = 0L
            var gaps = track.underrunCount
            val stamp = AudioTimestamp()
            var look = rate / 2L
            this.rate = rate
            total = 0
            while (running) {
                // Every time: headphones that come or go make Android start over with a full one.
                if (track.bufferSizeInFrames != queue.size) track.setBufferSizeInFrames(queue.size)
                NativeEngine.mix(handle, piece, rate)
                if (track.write(piece, 0, piece.size) <= 0) break
                wrote = true
                written += piece.size / 2
                val now = track.underrunCount
                if (now > gaps) queue.broke() else queue.played(piece.size / 2)
                gaps = now
                if (written >= look) {  // every second
                    look = written + rate
                    ahead = queue.size * 1000 / rate
                    breaks = gaps
                    fast = Build.VERSION.SDK_INT >= Build.VERSION_CODES.O &&
                        track.performanceMode == AudioTrack.PERFORMANCE_MODE_LOW_LATENCY
                    if (track.getTimestamp(stamp)) {
                        val late = (written - stamp.framePosition) * 1000 / rate - (System.nanoTime() - stamp.nanoTime) / 1_000_000
                        if (late in 1..5000) total = late.toInt()
                    }
                    // Headphones that came with another rate: at the old one they get no fast path.
                    if (nativeRate() != rate) return true
                }
                if (written > rate) delay = maxOf(delay, waiting(track, written, rate))
            }
            Log.i("mindstone", "sound at $rate Hz waited up to $delay ms, broke $gaps times, ended $ahead ms ahead, heard after $total ms")
            track.pause()
            track.flush()
        } catch (e: IllegalStateException) {
            // Not initialized: the same as not opening.
        } finally {
            track.release()
        }
        return wrote || !running
    }

    private fun nativeRate() = AudioTrack.getNativeOutputSampleRate(AudioManager.STREAM_MUSIC).takeIf { it > 0 } ?: 44_100

    /** What was written and not played yet, in ms. */
    private fun waiting(track: AudioTrack, written: Long, rate: Int): Int {
        val played = track.playbackHeadPosition.toLong() and 0xFFFFFFFFL  // an unsigned number that wraps
        return (((written - played) and 0xFFFFFFFFL) * 1000 / rate).toInt()
    }

    @Suppress("DEPRECATION")
    private fun AudioAttributes.Builder.oldLowLatency() = setFlags(AudioAttributes.FLAG_LOW_LATENCY)

    companion object {
        const val THREAD = "mindstone-sound"
    }
}
