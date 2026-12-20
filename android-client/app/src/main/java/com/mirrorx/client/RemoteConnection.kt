package com.mirrorx.client

import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString
import java.io.Closeable
import java.io.InputStream
import java.io.OutputStream
import java.io.PipedInputStream
import java.io.PipedOutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference

interface MirrorConnection : Closeable {
    val input: InputStream
    fun send(packet: ByteArray): Boolean
}

class TcpMirrorConnection(host: String, port: Int) : MirrorConnection {
    private val socket = Socket().apply {
        tcpNoDelay = true
        keepAlive = true
        connect(InetSocketAddress(host, port), 5000)
    }
    override val input: InputStream = socket.getInputStream()
    private val output: OutputStream = socket.getOutputStream()

    @Synchronized
    override fun send(packet: ByteArray): Boolean = runCatching {
        output.write(packet)
        output.flush()
        true
    }.getOrDefault(false)

    override fun close() = socket.close()
}

class RemoteMirrorConnection private constructor(
    private val webSocket: WebSocket,
    override val input: InputStream,
    private val pipeOutput: PipedOutputStream
) : MirrorConnection {
    override fun send(packet: ByteArray): Boolean =
        webSocket.send(ByteString.of(*packet))

    override fun close() {
        runCatching { webSocket.close(1000, "Client disconnected") }
        runCatching { webSocket.cancel() }
        runCatching { pipeOutput.close() }
        runCatching { input.close() }
    }

    companion object {
        private val client = OkHttpClient.Builder()
            .connectTimeout(10, TimeUnit.SECONDS)
            .readTimeout(0, TimeUnit.MILLISECONDS)
            .pingInterval(20, TimeUnit.SECONDS)
            .build()

        fun connect(relayBaseUrl: String, code: String): RemoteMirrorConnection {
            require(relayBaseUrl.startsWith("https://")) { "Remote relay must use HTTPS." }
            require(code.matches(Regex("\\d{8}"))) { "Remote connection code must be 8 digits." }

            val base = relayBaseUrl.trimEnd('/')
            val wsUrl = base.replaceFirst("https://", "wss://") +
                "/ws?role=android&code=$code"
            val pipeInput = PipedInputStream(2 * 1024 * 1024)
            val pipeOutput = PipedOutputStream(pipeInput)
            val opened = CountDownLatch(1)
            val failure = AtomicReference<Throwable?>(null)

            val request = Request.Builder().url(wsUrl).build()
            val socket = client.newWebSocket(request, object : WebSocketListener() {
                override fun onOpen(webSocket: WebSocket, response: Response) {
                    opened.countDown()
                }

                override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
                    try {
                        synchronized(pipeOutput) { pipeOutput.write(bytes.toByteArray()); pipeOutput.flush() }
                    } catch (_: Exception) {
                        webSocket.cancel()
                    }
                }

                override fun onClosing(webSocket: WebSocket, code: Int, reason: String) {
                    runCatching { pipeOutput.close() }
                }

                override fun onClosed(webSocket: WebSocket, code: Int, reason: String) {
                    runCatching { pipeOutput.close() }
                }

                override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                    failure.set(t)
                    opened.countDown()
                    runCatching { pipeOutput.close() }
                }
            })

            if (!opened.await(12, TimeUnit.SECONDS)) {
                socket.cancel()
                pipeInput.close()
                pipeOutput.close()
                throw java.net.SocketTimeoutException("Timed out connecting to MIRRORX relay.")
            }
            failure.get()?.let {
                socket.cancel()
                pipeInput.close()
                pipeOutput.close()
                throw java.io.IOException("Could not connect to relay: ${it.message}", it)
            }
            return RemoteMirrorConnection(socket, pipeInput, pipeOutput)
        }
    }
}
