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
    private fun start(width: Int, height: Int, sps: ByteArray, pps: ByteArray) {
        require(width > 0 && height > 0)
        if (codec != null && width == currentWidth && height == currentHeight) return
        stop()
        val format = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, width, height)
        format.setByteBuffer("csd-0", ByteBuffer.wrap(sps))
        format.setByteBuffer("csd-1", ByteBuffer.wrap(pps))
        val instance = MediaCodec.createDecoderByType(MediaFormat.MIMETYPE_VIDEO_AVC)
        try {
            instance.configure(format, surface, null, 0)
            instance.start()
            codec = instance
            currentWidth = width
            currentHeight = height
        } catch (error: Exception) {
            runCatching { instance.release() }
            throw error
        }
    }

    @Synchronized
    fun queueAccessUnit(data: ByteArray, width: Int, height: Int, presentationTimeUs: Long) {
        try {
            if (codec == null || width != currentWidth || height != currentHeight) {
                if (codec != null) stop()
                val (sps, pps, hasIdr) = extractParameterSetsAndKeyframe(data)
                // A fresh decoder must begin on an IDR access unit with its SPS/PPS.
                if (sps == null || pps == null || !hasIdr) return
                start(width, height, sps, pps)
            }
            val activeCodec = codec ?: return
            val inputIndex = activeCodec.dequeueInputBuffer(10_000)
            if (inputIndex >= 0) {
                val input = activeCodec.getInputBuffer(inputIndex)
                if (input != null && data.size <= input.capacity()) {
                    input.clear()
                    input.put(data)
                    activeCodec.queueInputBuffer(inputIndex, 0, data.size, presentationTimeUs, 0)
                } else {
                    // Release the dequeued input slot; the next complete access unit can be used.
                    activeCodec.queueInputBuffer(inputIndex, 0, 0, presentationTimeUs, 0)
                }
            }
            val info = MediaCodec.BufferInfo()
            while (true) {
                val outputIndex = activeCodec.dequeueOutputBuffer(info, 0)
                if (outputIndex < 0) break
                activeCodec.releaseOutputBuffer(outputIndex, true)
            }
        } catch (_: Exception) {
            // Reinitialize only after the next repeated SPS/PPS + IDR access unit.
            stop()
        }
    }

    private fun extractParameterSetsAndKeyframe(
        data: ByteArray
    ): Triple<ByteArray?, ByteArray?, Boolean> {
        var sps: ByteArray? = null
        var pps: ByteArray? = null
        var hasIdr = false
        var cursor = 0
        while (cursor < data.size - 4) {
            val startCodeSize = when {
                cursor + 3 < data.size && data[cursor] == 0.toByte() &&
                    data[cursor + 1] == 0.toByte() && data[cursor + 2] == 0.toByte() &&
                    data[cursor + 3] == 1.toByte() -> 4
                data[cursor] == 0.toByte() && data[cursor + 1] == 0.toByte() &&
                    data[cursor + 2] == 1.toByte() -> 3
                else -> 0
            }
            if (startCodeSize == 0) {
                cursor++
                continue
            }
            val nalStart = cursor + startCodeSize
            var next = nalStart
            while (next < data.size - 3) {
                if (data[next] == 0.toByte() && data[next + 1] == 0.toByte() &&
                    (data[next + 2] == 1.toByte() ||
                     (data[next + 2] == 0.toByte() && data[next + 3] == 1.toByte()))) break
                next++
            }
            val nalEnd = if (next >= data.size - 3) data.size else next
            if (nalStart < nalEnd) {
                when (data[nalStart].toInt() and 0x1f) {
                    5 -> hasIdr = true
                    7 -> if (sps == null) sps = data.copyOfRange(cursor, nalEnd)
                    8 -> if (pps == null) pps = data.copyOfRange(cursor, nalEnd)
                }
            }
            cursor = if (nalEnd > cursor) nalEnd else cursor + 1
        }
        return Triple(sps, pps, hasIdr)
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
