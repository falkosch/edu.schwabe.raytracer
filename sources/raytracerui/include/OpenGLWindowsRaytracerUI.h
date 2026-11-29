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

        bool hasPendingResult{false};

        bool showControls{false};

        bool showMetrics{false};

        bool showConfig{false};

        bool showLog{false};

        bool showExplorer{false};

        int balancerIndex{1};

        int sceneBalancerThreshold{25};

        int meshBalancerIndex{1};

        int meshBalancerThreshold{5};

        Scene* scene{};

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

    public:
        // A hidden window shows nothing (--exit-after-render)
        OpenGLWindowsRaytracerUI(
            Raytracer& raytracer, const RaytraceParameters& parameters, const Size2& fastPreviewSize,
            Scene& scene, SceneSession& session, bool hidden
        );

        ~OpenGLWindowsRaytracerUI() override;

        void notifyUpdate(const RaytraceConfiguration& configuration) override;
    };
}
