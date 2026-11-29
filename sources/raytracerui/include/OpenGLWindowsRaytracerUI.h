#pragma once

#include "SceneExplorer.h"
#include "WindowsRaytracerUI.h"

#include <GL/glew.h>

#include <GL/gl.h>

#include <mutex>

namespace raytracerui
{
    using namespace vectorization;
    using namespace raytracer;

    class OpenGLWindowsRaytracerUI : public WindowsRaytracerUI
    {
        HDC hDC;

        HGLRC hGLRC;

        GLuint outputSurface;

        std::mutex pendingMutex;

        RaytraceConfiguration pendingConfig{};

        // The layout of the scene model the pending image shows (SceneSession::compiledLayout), for picking in it
        ASizeT pendingLayout{};

        bool hasPendingResult{false};

        bool showControls{false};

        bool showMetrics{false};

        bool showConfig{false};

        bool showLog{false};

        bool showExplorer{false};

        SceneExplorer explorer;

    protected:
        void reshape(const Size2& newSize) override;

        void display() override;

        void repaint() override;

        void onRenderComplete() override;

        void onTogglePanel(WPARAM key) override;

        LRESULT forwardInputMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) override;

    private:
        void renderUI();

        // The Metrics panel's Selection: what the compiled scene knows of the selected light or object
        void drawSelectionMetrics() const;

    public:
        // A hidden window shows nothing (--exit-after-render)
        OpenGLWindowsRaytracerUI(
            Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize,
            SceneSession& session, bool hidden
        );

        ~OpenGLWindowsRaytracerUI() override;

        void notifyUpdate(const RaytraceConfiguration& configuration) override;
    };
}
