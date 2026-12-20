package com.mirrorx.client

import android.media.MediaCodec
import android.media.MediaFormat
import android.view.Surface
import java.nio.ByteBuffer

class H264Decoder(private val surface: Surface) {
    private var codec: MediaCodec? = null
    private var currentWidth = 0
    private var currentHeight = 0

    @Synchronized
    fun start(width: Int, height: Int) {
        require(width > 0 && height > 0)
        if (codec != null && width == currentWidth && height == currentHeight) return
        stop()
        val format = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, width, height)
        val instance = MediaCodec.createDecoderByType(MediaFormat.MIMETYPE_VIDEO_AVC)
        instance.configure(format, surface, null, 0)
        instance.start()
        codec = instance
        currentWidth = width
        currentHeight = height
    }

    @Synchronized
    fun queueAccessUnit(data: ByteArray, presentationTimeUs: Long) {
        val decoder = codec ?: return
        val inputIndex = decoder.dequeueInputBuffer(10_000)
        if (inputIndex >= 0) {
            val input = decoder.getInputBuffer(inputIndex)
            if (input != null && data.size <= input.capacity()) {
                input.clear()
                input.put(data)
                decoder.queueInputBuffer(inputIndex, 0, data.size, presentationTimeUs, 0)
            } else {
                decoder.queueInputBuffer(inputIndex, 0, 0, presentationTimeUs, 0)
            }
        }
        val info = MediaCodec.BufferInfo()
        while (true) {
            val outputIndex = decoder.dequeueOutputBuffer(info, 0)
            if (outputIndex < 0) break
            decoder.releaseOutputBuffer(outputIndex, true)
        }
    }

    @Synchronized
    fun stop() {
        codec?.let { instance ->
            runCatching { instance.stop() }
            runCatching { instance.release() }
        }
        codec = null
        currentWidth = 0
        currentHeight = 0
    }
}
