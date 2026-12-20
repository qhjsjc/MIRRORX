package com.mirrorx.client

import android.app.Activity
import android.os.Bundle
import android.view.SurfaceHolder
import android.view.View
import android.view.WindowManager
import android.view.SurfaceView
import android.view.inputmethod.EditorInfo
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.io.EOFException
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.concurrent.thread

class MainActivity : Activity(), SurfaceHolder.Callback {
    private lateinit var host: EditText
    private lateinit var port: EditText
    private lateinit var pin: EditText
    private lateinit var displayIndex: EditText
    private lateinit var fps: EditText
    private lateinit var bitrate: EditText
    private lateinit var textToPc: EditText
    private lateinit var status: TextView
    private lateinit var connectButton: Button
    private lateinit var settingsPanel: LinearLayout
    private lateinit var settingsToggle: Button
    private lateinit var preview: SurfaceView
    @Volatile private var decoder: H264Decoder? = null
    @Volatile private var activeConnection: MirrorConnection? = null
    @Volatile private var connecting = false
    @Volatile private var disconnectRequested = false
    private val outputLock = Any()
    private var lastTouchY = 0f
    private var downX = 0f
    private var downY = 0f
    private var dragging = false
    private val wheelThreshold = 48f

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(20, 24, 20, 16)
        }
        settingsPanel = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        val preferences = getSharedPreferences("mirrorx_settings", MODE_PRIVATE)
        host = EditText(this).apply { hint = "PC IP or relay URL (https://...)"; setText(preferences.getString("host", "")) }
        port = EditText(this).apply { hint = "Port"; setText(preferences.getString("port", "47990")); inputType = 2 }
        pin = EditText(this).apply { hint = "Local: 6 digits / Remote: 8 digits"; inputType = 2; setText(preferences.getString("pin", "")) }
        displayIndex = EditText(this).apply { hint = "Monitor index (0 = main)"; setText(preferences.getString("display", "0")); inputType = 2 }
        fps = EditText(this).apply { hint = "Frame rate (15 / 30 / 60)"; setText(preferences.getString("fps", "60")); inputType = 2 }
        bitrate = EditText(this).apply { hint = "Video bitrate Kbps (1000–50000)"; setText(preferences.getString("bitrate", "12000")); inputType = 2 }
        textToPc = EditText(this).apply {
            hint = "Type text to send to PC"
            setSingleLine(true)
            imeOptions = EditorInfo.IME_ACTION_SEND
            setOnEditorActionListener { _, actionId, _ ->
                if (actionId == EditorInfo.IME_ACTION_SEND) {
                    sendTextToPc()
                    true
                } else false
            }
        }
        status = TextView(this).apply { text = "For remote access, enter the MIRRORX relay HTTPS address and 8-digit code." }
        preview = SurfaceView(this).apply { holder.addCallback(this@MainActivity) }
        preview.isFocusableInTouchMode = true
        preview.setOnClickListener { preview.requestFocus() }
        preview.setOnTouchListener { view, event ->
            val nx = (event.x / view.width.coerceAtLeast(1)).coerceIn(0f, 1f)
            val ny = (event.y / view.height.coerceAtLeast(1)).coerceIn(0f, 1f)
            when (event.actionMasked) {
                android.view.MotionEvent.ACTION_DOWN -> {
                    downX = event.x
                    downY = event.y
                    lastTouchY = event.y
                    dragging = false
                    preview.requestFocus()
                    sendInput(0, 0, nx, ny, 0)
                }
                android.view.MotionEvent.ACTION_POINTER_DOWN -> {
                    if (dragging) {
                        sendInput(1, 0, nx, ny, 1)
                        dragging = false
                    }
                    lastTouchY = event.y
                }
                android.view.MotionEvent.ACTION_MOVE -> {
                    if (event.pointerCount >= 2) {
                        val delta = lastTouchY - event.y
                        if (kotlin.math.abs(delta) >= wheelThreshold) {
                            sendInput(2, 1, nx, ny, if (delta > 0) 120 else -120)
                            lastTouchY = event.y
                        }
                    } else {
                        val moved = kotlin.math.hypot(
                            (event.x - downX).toDouble(), (event.y - downY).toDouble()
                        )
                        if (moved >= 24.0 && !dragging) {
                            sendInput(1, 1, nx, ny, 1)
                            dragging = true
                        }
                        sendInput(0, 0, nx, ny, 0)
                    }
                }
                android.view.MotionEvent.ACTION_UP -> {
                    sendInput(0, 0, nx, ny, 0)
                    if (dragging) {
                        sendInput(1, 0, nx, ny, 1)
                        dragging = false
                    } else if (kotlin.math.hypot((event.x - downX).toDouble(), (event.y - downY).toDouble()) < 24.0) {
                        val mouseButton = if (event.eventTime - event.downTime >= 500L) 2 else 1
                        sendInput(1, 1, nx, ny, mouseButton)
                        sendInput(1, 0, nx, ny, mouseButton)
                    }
                }
                android.view.MotionEvent.ACTION_CANCEL -> {
                    if (dragging) sendInput(1, 0, nx, ny, 1)
                    dragging = false
                }
            }
            true
        }
        connectButton = Button(this).apply {
            text = "Connect"
            setOnClickListener { connectToPc() }
        }
        settingsPanel.addView(host)
        settingsPanel.addView(port)
        settingsPanel.addView(pin)
        settingsPanel.addView(displayIndex)
        settingsPanel.addView(fps)
        settingsPanel.addView(bitrate)
        settingsPanel.addView(textToPc)
        settingsPanel.addView(Button(this).apply {
            text = "Send text to PC"
            setOnClickListener { sendTextToPc() }
        })
        settingsPanel.addView(connectButton)
        settingsToggle = Button(this).apply {
            text = "Hide settings"
            setOnClickListener {
                val show = settingsPanel.visibility != View.VISIBLE
                settingsPanel.visibility = if (show) View.VISIBLE else View.GONE
                text = if (show) "Hide settings" else "Show settings"
            }
        }
        root.addView(ScrollView(this).apply { addView(settingsPanel) }, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT
        ))
        root.addView(settingsToggle)
        root.addView(status)
        root.addView(preview, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f
        ))
        setContentView(root)
        if (preferences.getBoolean("auto_connect", false) && host.text.isNotBlank() && pin.text.isNotBlank()) {
            settingsPanel.visibility = View.GONE
            settingsToggle.text = "Show settings"
            status.text = "Saved PC found. Connecting automatically…"
            root.postDelayed({ if (!isFinishing && !connecting) connectToPc() }, 700)
        }
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        decoder = H264Decoder(holder.surface)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) = Unit

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        decoder?.stop()
        decoder = null
    }

    private fun connectToPc() {
        if (connecting) {
            disconnectRequested = true
            activeConnection?.close()
            status.text = "Disconnecting…"
            connectButton.text = "Disconnecting…"
            connectButton.isEnabled = false
            return
        }
        val address = host.text.toString().trim()
        val remoteMode = address.startsWith("https://", ignoreCase = true)
        val portNumber = port.text.toString().toIntOrNull()
        val pinText = pin.text.toString().trim()
        val pinNumber = pinText.toIntOrNull()
        val displayNumber = displayIndex.text.toString().toIntOrNull()
        val fpsNumber = fps.text.toString().toIntOrNull()
        val bitrateNumber = bitrate.text.toString().toIntOrNull()
        val pinValid = if (remoteMode) pinNumber != null && pinNumber in 10000000..99999999
                       else pinNumber != null && pinNumber in 100000..999999
        if (address.isBlank() || (!remoteMode && (portNumber == null || portNumber !in 1..65535)) ||
            !pinValid || displayNumber == null || displayNumber !in 0..15 ||
            fpsNumber == null || fpsNumber !in listOf(15, 30, 60) ||
            bitrateNumber == null || bitrateNumber !in 1000..50000) {
            status.text = "Check relay/IP address, pairing code, monitor, FPS, and bitrate."
            return
        }
        getSharedPreferences("mirrorx_settings", MODE_PRIVATE).edit()
            .putString("host", address)
            .putString("port", (portNumber ?: 47990).toString())
            .putString("display", displayNumber.toString())
            .putString("fps", fpsNumber.toString())
            .putString("bitrate", bitrateNumber.toString())
            .putString("pin", pinText)
            .putBoolean("auto_connect", true)
            .apply()
        disconnectRequested = false
        connecting = true
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        status.text = if (remoteMode) "Connecting to MIRRORX relay…" else "Connecting to PC…"
        connectButton.text = "Disconnect"
        thread(name = "MIRRORX-network") {
            var lastError: Exception? = null
            var connection: MirrorConnection? = null
            try {
                for (attempt in 0..2) {
                    if (!connecting || disconnectRequested) break
                    try {
                        val active = if (remoteMode) {
                            RemoteMirrorConnection.connect(address, pinText)
                        } else {
                            TcpMirrorConnection(address, portNumber!!)
                        }
                        connection = active
                        activeConnection = active
                        val payload = ByteBuffer.allocate(14).order(ByteOrder.LITTLE_ENDIAN)
                            .putInt(pinNumber!!).putShort(2).putShort(displayNumber.toShort())
                            .putShort(fpsNumber.toShort()).putInt(bitrateNumber).array()
                        writePacket(active, 1, payload)
                        val (type, response) = readPacket(active.input)
                        if (type != 4) throw IllegalStateException("Unexpected pairing response")
                        val result = String(response, Charsets.UTF_8)
                        if (result != "PAIRING_ACCEPTED") throw IllegalStateException(result)
                        runOnUiThread {
                            status.text = if (remoteMode) "Remote paired. Waiting for video…" else "Paired. Waiting for video stream…"
                            settingsPanel.visibility = View.GONE
                            settingsToggle.text = "Show settings"
                            preview.requestFocus()
                        }
                        var lastFrameStatusAt = 0L
                        while (connecting && !disconnectRequested) {
                            val (packetType, data) = readPacket(active.input)
                            if (packetType == 4) {
                                val notice = String(data, Charsets.UTF_8)
                                if (notice == "VIDEO_UNAVAILABLE_INPUT_ONLY") {
                                    runOnUiThread { status.text = "Paired. Video unavailable; remote input channel is ready." }
                                }
                                continue
                            }
                            if (packetType != 2 || data.size < 16) continue
                            val frame = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
                            val width = frame.int
                            val height = frame.int
                            val pts = frame.long
                            if (width !in 1..8192 || height !in 1..8192) continue
                            val encoded = ByteArray(data.size - 16)
                            frame.get(encoded)
                            val target = decoder
                            if (target != null && encoded.isNotEmpty()) {
                                target.queueAccessUnit(encoded, width, height, pts)
                                val now = android.os.SystemClock.elapsedRealtime()
                                if (now - lastFrameStatusAt >= 1000L) {
                                    lastFrameStatusAt = now
                                    runOnUiThread { status.text = "Receiving video: ${width}×${height}" }
                                }
                            }
                        }
                        lastError = null
                        break
                    } catch (e: Exception) {
                        lastError = e
                        connection?.close()
                        connection = null
                        activeConnection = null
                        if (attempt < 2 && connecting && !disconnectRequested) {
                            runOnUiThread { status.text = "Connection lost. Retrying (${attempt + 1}/3)…" }
                            Thread.sleep(1000)
                        } else {
                            throw e
                        }
                    }
                }
                if (disconnectRequested || (lastError == null && connecting)) {
                    runOnUiThread { status.text = "Disconnected." }
                }
            } catch (e: Exception) {
                if (connecting && !disconnectRequested) runOnUiThread {
                    status.text = "Disconnected: ${e.message ?: "connection closed"}"
                    settingsPanel.visibility = View.VISIBLE
                    settingsToggle.text = "Hide settings"
                }
            } finally {
                connection?.close()
                activeConnection = null
                decoder?.stop()
                connecting = false
                disconnectRequested = false
                runOnUiThread {
                    window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    connectButton.text = "Connect"
                    connectButton.isEnabled = true
                }
            }
        }
    }

    private fun sendTextToPc() {
        if (activeConnection == null) {
            status.text = "Connect to the PC before sending text."
            return
        }
        val message = textToPc.text.toString()
        message.forEach { character ->
            sendInput(4, 1, 0f, 0f, character.code)
            sendInput(4, 0, 0f, 0f, character.code)
        }
        textToPc.text.clear()
        preview.requestFocus()
    }

    private fun windowsVirtualKey(keyCode: Int): Int? = when (keyCode) {
        in android.view.KeyEvent.KEYCODE_A..android.view.KeyEvent.KEYCODE_Z ->
            0x41 + (keyCode - android.view.KeyEvent.KEYCODE_A)
        in android.view.KeyEvent.KEYCODE_0..android.view.KeyEvent.KEYCODE_9 ->
            0x30 + (keyCode - android.view.KeyEvent.KEYCODE_0)
        android.view.KeyEvent.KEYCODE_ENTER -> 0x0D
        android.view.KeyEvent.KEYCODE_ESCAPE -> 0x1B
        android.view.KeyEvent.KEYCODE_DEL -> 0x08
        android.view.KeyEvent.KEYCODE_TAB -> 0x09
        android.view.KeyEvent.KEYCODE_SPACE -> 0x20
        android.view.KeyEvent.KEYCODE_DPAD_LEFT -> 0x25
        android.view.KeyEvent.KEYCODE_DPAD_UP -> 0x26
        android.view.KeyEvent.KEYCODE_DPAD_RIGHT -> 0x27
        android.view.KeyEvent.KEYCODE_DPAD_DOWN -> 0x28
        android.view.KeyEvent.KEYCODE_HOME -> 0x24
        android.view.KeyEvent.KEYCODE_MOVE_END -> 0x23
        android.view.KeyEvent.KEYCODE_FORWARD_DEL -> 0x2E
        android.view.KeyEvent.KEYCODE_PAGE_UP -> 0x21
        android.view.KeyEvent.KEYCODE_PAGE_DOWN -> 0x22
        android.view.KeyEvent.KEYCODE_INSERT -> 0x2D
        android.view.KeyEvent.KEYCODE_SHIFT_LEFT, android.view.KeyEvent.KEYCODE_SHIFT_RIGHT -> 0x10
        android.view.KeyEvent.KEYCODE_CTRL_LEFT, android.view.KeyEvent.KEYCODE_CTRL_RIGHT -> 0x11
        android.view.KeyEvent.KEYCODE_ALT_LEFT, android.view.KeyEvent.KEYCODE_ALT_RIGHT -> 0x12
        android.view.KeyEvent.KEYCODE_META_LEFT, android.view.KeyEvent.KEYCODE_META_RIGHT -> 0x5B
        in android.view.KeyEvent.KEYCODE_F1..android.view.KeyEvent.KEYCODE_F12 ->
            0x70 + (keyCode - android.view.KeyEvent.KEYCODE_F1)
        else -> null
    }

    override fun onKeyDown(keyCode: Int, event: android.view.KeyEvent): Boolean {
        val vk = windowsVirtualKey(keyCode) ?: return super.onKeyDown(keyCode, event)
        if (::preview.isInitialized && preview.hasFocus()) {
            sendInput(3, 1, 0f, 0f, vk)
            return true
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: android.view.KeyEvent): Boolean {
        val vk = windowsVirtualKey(keyCode) ?: return super.onKeyUp(keyCode, event)
        if (::preview.isInitialized && preview.hasFocus()) {
            sendInput(3, 0, 0f, 0f, vk)
            return true
        }
        return super.onKeyUp(keyCode, event)
    }

    private fun sendInput(kind: Int, action: Int, x: Float, y: Float, code: Int) {
        val connection = activeConnection ?: return
        val payload = ByteBuffer.allocate(14).order(ByteOrder.LITTLE_ENDIAN)
            .put(kind.toByte()).put(action.toByte()).putFloat(x).putFloat(y).putInt(code).array()
        runCatching { synchronized(outputLock) { writePacket(connection, 3, payload) } }
    }

    private fun writePacket(connection: MirrorConnection, type: Int, payload: ByteArray) {
        val packet = ByteBuffer.allocate(10 + payload.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(0x5852494D).putShort(type.toShort()).putInt(payload.size).put(payload).array()
        if (!connection.send(packet)) throw java.io.IOException("Connection send failed")
    }

    private fun readPacket(input: InputStream): Pair<Int, ByteArray> {
        val header = ByteArray(10)
        readFully(input, header)
        val parsed = ByteBuffer.wrap(header).order(ByteOrder.LITTLE_ENDIAN)
        if (parsed.int != 0x5852494D) throw IllegalStateException("Invalid packet magic")
        val type = parsed.short.toInt() and 0xffff
        val length = parsed.int
        if (length !in 0..(16 * 1024 * 1024)) throw IllegalStateException("Invalid packet length")
        val payload = ByteArray(length)
        readFully(input, payload)
        return type to payload
    }

    private fun readFully(input: java.io.InputStream, data: ByteArray) {
        var offset = 0
        while (offset < data.size) {
            val count = input.read(data, offset, data.size - offset)
            if (count < 0) throw EOFException("Server closed the connection")
            offset += count
        }
    }

    override fun onDestroy() {
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        disconnectRequested = true
        connecting = false
        activeConnection?.close()
        decoder?.stop()
        super.onDestroy()
    }
}
