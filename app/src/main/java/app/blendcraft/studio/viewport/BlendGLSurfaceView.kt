package app.blendcraft.studio.viewport

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import app.blendcraft.studio.model.TransformToolMode
import app.blendcraft.studio.nativebridge.NativeEngine
import app.blendcraft.studio.touch.ViewportTouchController
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class BlendGLSurfaceView(
    context: Context,
    private val engine: NativeEngine,
    private val onModelPicked: (Int) -> Unit,
    private val onLongPressModel: (Int, Float, Float) -> Unit,
    private val onSceneMutated: () -> Unit
) : GLSurfaceView(context) {

    var cameraSensitivity: Float = 1.0f

    val touchController = ViewportTouchController(context, object : ViewportTouchController.Listener {
        override fun onInteractionChanged(interacting: Boolean) {
            engine.setInteracting(interacting)
        }

        override fun onOrbit(dxNorm: Float, dyNorm: Float) {
            engine.orbitCamera(dxNorm, dyNorm, cameraSensitivity)
        }

        override fun onPan(dxNorm: Float, dyNorm: Float) {
            engine.panCamera(dxNorm, dyNorm, cameraSensitivity)
        }

        override fun onZoom(scaleFactor: Float) {
            engine.zoomCamera(scaleFactor, cameraSensitivity)
        }

        override fun onDragModel(dxNorm: Float, dyNorm: Float, vertical: Boolean) {
            val aspect = width.coerceAtLeast(1).toFloat() / height.coerceAtLeast(1).toFloat()
            engine.dragSelectedModel(dxNorm, dyNorm, aspect, vertical)
            onSceneMutated()
        }

        override fun onTap(normX: Float, normY: Float) {
            val aspect = width.coerceAtLeast(1).toFloat() / height.coerceAtLeast(1).toFloat()
            val picked = engine.pickModel(normX, normY, aspect)
            onModelPicked(picked)
        }

        override fun onLongPress(normX: Float, normY: Float, screenX: Float, screenY: Float) {
            val aspect = width.coerceAtLeast(1).toFloat() / height.coerceAtLeast(1).toFloat()
            val picked = engine.pickModel(normX, normY, aspect)
            if (picked >= 0) {
                onLongPressModel(picked, screenX, screenY)
            }
        }
    })

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 24, 0)
        preserveEGLContextOnPause = true
        setRenderer(object : Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                engine.initGl()
            }

            override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                engine.resize(width, height)
            }

            override fun onDrawFrame(gl: GL10?) {
                engine.renderFrame()
            }
        })
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun setToolMode(mode: TransformToolMode) {
        touchController.toolMode = mode
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        return touchController.onTouchEvent(event, width, height)
    }

    fun releaseGlOnThread() {
        queueEvent { engine.releaseGl() }
    }
}
