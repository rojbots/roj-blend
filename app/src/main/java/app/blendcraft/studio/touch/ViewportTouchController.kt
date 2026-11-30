package app.blendcraft.studio.touch

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.view.MotionEvent
import android.view.ViewConfiguration
import app.blendcraft.studio.model.TransformToolMode
import kotlin.math.hypot

/**
 * Conflict-free mobile-first 3D touch gesture controller:
 * - 1 finger drag: Orbit camera (or Move selected model when Move Mode is enabled)
 * - 2 finger pinch: Zoom camera smoothly
 * - 2 finger drag: Pan camera target
 * - Single tap: Raycast select model
 * - Long press (450ms): Select model under finger & trigger contextual quick menu
 */
class ViewportTouchController(
    context: Context,
    private val listener: Listener
) {
    interface Listener {
        fun onInteractionChanged(interacting: Boolean)
        fun onOrbit(dxNorm: Float, dyNorm: Float)
        fun onPan(dxNorm: Float, dyNorm: Float)
        fun onZoom(scaleFactor: Float)
        fun onDragModel(dxNorm: Float, dyNorm: Float, vertical: Boolean)
        fun onTap(normX: Float, normY: Float)
        fun onLongPress(normX: Float, normY: Float, screenX: Float, screenY: Float)
    }

    var toolMode: TransformToolMode = TransformToolMode.ORBIT
    var touchSensitivity: Float = 1.0f

    private val touchSlop = ViewConfiguration.get(context).scaledTouchSlop.toFloat()
    private val handler = Handler(Looper.getMainLooper())

    private enum class GestureState { IDLE, SINGLE_PENDING, SINGLE_DRAG, TWO_FINGER }
    private var state = GestureState.IDLE

    private var downX = 0f
    private var downY = 0f
    private var lastX = 0f
    private var lastY = 0f

    private var lastMidX = 0f
    private var lastMidY = 0f
    private var lastSpan = 0f
    private var longPressTriggered = false
    private var viewW = 1f
    private var viewH = 1f

    private val longPressRunnable = Runnable {
        if (state == GestureState.SINGLE_PENDING) {
            longPressTriggered = true
            state = GestureState.IDLE
            listener.onInteractionChanged(false)
            listener.onLongPress(downX / viewW, downY / viewH, downX, downY)
        }
    }

    fun onTouchEvent(event: MotionEvent, width: Int, height: Int): Boolean {
        viewW = width.coerceAtLeast(1).toFloat()
        viewH = height.coerceAtLeast(1).toFloat()

        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                handler.removeCallbacks(longPressRunnable)
                downX = event.x
                downY = event.y
                lastX = event.x
                lastY = event.y
                longPressTriggered = false
                state = GestureState.SINGLE_PENDING
                listener.onInteractionChanged(true)
                handler.postDelayed(longPressRunnable, 450L)
            }

            MotionEvent.ACTION_POINTER_DOWN -> {
                handler.removeCallbacks(longPressRunnable)
                if (event.pointerCount >= 2) {
                    state = GestureState.TWO_FINGER
                    lastMidX = (event.getX(0) + event.getX(1)) * 0.5f
                    lastMidY = (event.getY(0) + event.getY(1)) * 0.5f
                    lastSpan = hypot(event.getX(1) - event.getX(0), event.getY(1) - event.getY(0)).coerceAtLeast(1f)
                }
            }

            MotionEvent.ACTION_MOVE -> {
                if (state == GestureState.TWO_FINGER && event.pointerCount >= 2) {
                    val midX = (event.getX(0) + event.getX(1)) * 0.5f
                    val midY = (event.getY(0) + event.getY(1)) * 0.5f
                    val span = hypot(event.getX(1) - event.getX(0), event.getY(1) - event.getY(0)).coerceAtLeast(1f)

                    val dx = (midX - lastMidX) / viewW * touchSensitivity
                    val dy = (midY - lastMidY) / viewH * touchSensitivity
                    if (hypot(dx.toDouble(), dy.toDouble()) > 0.0005) {
                        listener.onPan(dx, dy)
                    }

                    val scaleFactor = (span / lastSpan).coerceIn(0.85f, 1.18f)
                    if (kotlin.math.abs(scaleFactor - 1f) > 0.002f) {
                        listener.onZoom(scaleFactor)
                    }

                    lastMidX = midX
                    lastMidY = midY
                    lastSpan = span
                } else if (state == GestureState.SINGLE_PENDING || state == GestureState.SINGLE_DRAG) {
                    val distFromDown = hypot(event.x - downX, event.y - downY)
                    if (state == GestureState.SINGLE_PENDING && distFromDown > touchSlop) {
                        handler.removeCallbacks(longPressRunnable)
                        state = GestureState.SINGLE_DRAG
                    }
                    if (state == GestureState.SINGLE_DRAG) {
                        val dx = (event.x - lastX) / viewW * touchSensitivity
                        val dy = (event.y - lastY) / viewH * touchSensitivity
                        when (toolMode) {
                            TransformToolMode.ORBIT -> listener.onOrbit(dx, dy)
                            TransformToolMode.MOVE_XZ -> listener.onDragModel(dx, dy, false)
                            TransformToolMode.MOVE_Y -> listener.onDragModel(dx, dy, true)
                        }
                    }
                    lastX = event.x
                    lastY = event.y
                }
            }

            MotionEvent.ACTION_POINTER_UP -> {
                if (event.pointerCount <= 2) {
                    // Prevent sudden camera jump when lifting one of two fingers
                    state = GestureState.IDLE
                    listener.onInteractionChanged(false)
                }
            }

            MotionEvent.ACTION_UP -> {
                handler.removeCallbacks(longPressRunnable)
                if (state == GestureState.SINGLE_PENDING && !longPressTriggered) {
                    listener.onTap(event.x / viewW, event.y / viewH)
                }
                state = GestureState.IDLE
                listener.onInteractionChanged(false)
            }

            MotionEvent.ACTION_CANCEL -> {
                handler.removeCallbacks(longPressRunnable)
                state = GestureState.IDLE
                listener.onInteractionChanged(false)
            }
        }
        return true
    }
}
