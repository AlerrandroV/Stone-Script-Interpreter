package io.github.alerrandrov.mindstone

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioTimestamp
import android.media.AudioTrack
import android.os.Build
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Test
import org.junit.runner.RunWith

/** Temporary: how long the sound waits in each kind of output. */
@RunWith(AndroidJUnit4::class)
class SoundProbeTest {
    private val manager = InstrumentationRegistry.getInstrumentation().targetContext
        .getSystemService(Context.AUDIO_SERVICE) as AudioManager

    private fun probe(name: String, rate: Int, burst: Int, low: Boolean, small: Boolean) {
        val least = AudioTrack.getMinBufferSize(rate, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT)
        val attributes = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
        @Suppress("DEPRECATION")
        if (low && Build.VERSION.SDK_INT < 26) attributes.setFlags(AudioAttributes.FLAG_LOW_LATENCY)
        val builder = AudioTrack.Builder().setAudioAttributes(attributes.build())
            .setAudioFormat(
                AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build(),
            )
            .setBufferSizeInBytes(2 * least)
        if (low && Build.VERSION.SDK_INT >= 26) builder.setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
        val track = builder.build()
        val capacity = track.bufferSizeInFrames
        if (small) track.setBufferSizeInFrames(2 * burst)
        val done = Thread {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO)
            track.play()
            val piece = ShortArray(2 * 256)
            var written = 0L
            var late = 0
            var total = 0L
            var count = 0
            var most = 0L
            var began = 0L
            val start = System.nanoTime()
            while (System.nanoTime() - start < 5_000_000_000L) {
                val n = track.write(piece, 0, piece.size)
                if (n <= 0) break
                written += n / 2
                if (began == 0L && track.playbackHeadPosition > 0) began = System.nanoTime() - start
                if (small && track.underrunCount > late) {
                    late = track.underrunCount
                    track.setBufferSizeInFrames(track.bufferSizeInFrames + burst)
                }
                if (System.nanoTime() - start > 3_000_000_000L) {
                    val wait = written - (track.playbackHeadPosition.toLong() and 0xFFFFFFFFL)
                    total += wait
                    most = maxOf(most, wait)
                    count++
                }
            }
            val stamp = AudioTimestamp()
            val out = if (track.getTimestamp(stamp)) {
                (written - stamp.framePosition) * 1000 / rate - (System.nanoTime() - stamp.nanoTime) / 1_000_000
            } else -1
            val mode = if (Build.VERSION.SDK_INT >= 26) track.performanceMode else -1
            Log.i("PROBE", "$name rate=$rate least=${least / 4} capacity=$capacity size=${track.bufferSizeInFrames} mode=$mode " +
                "underruns=${track.underrunCount} began=${began / 1_000_000}ms queue=${total * 1000 / maxOf(count, 1) / rate}ms " +
                "most=${most * 1000 / rate}ms untilHeard=${out}ms")
            track.release()
        }
        done.start()
        done.join(15_000)
        if (done.isAlive) {
            Log.i("PROBE", "$name STUCK state=${track.playState} head=${track.playbackHeadPosition}")
            track.release()
        }
    }

    @Test
    fun measure() {
        val rate = manager.getProperty(AudioManager.PROPERTY_OUTPUT_SAMPLE_RATE)?.toIntOrNull() ?: 44100
        val burst = manager.getProperty(AudioManager.PROPERTY_OUTPUT_FRAMES_PER_BUFFER)?.toIntOrNull() ?: 256
        Log.i("PROBE", "sdk=${Build.VERSION.SDK_INT} native=$rate burst=$burst")
        probe("A-current", 44100, burst, low = false, small = false)
        probe("B-native", rate, burst, low = false, small = false)
        probe("C-low", rate, burst, low = true, small = false)
        probe("D-small", 44100, burst, low = false, small = true)
        probe("E-native-small", rate, burst, low = false, small = true)
        probe("F-native-low-small", rate, burst, low = true, small = true)
        probe("G-44100-low-small", 44100, burst, low = true, small = true)
    }
}
