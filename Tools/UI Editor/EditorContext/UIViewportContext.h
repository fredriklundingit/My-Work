#pragma once
#include <tge/graphics/RenderTarget.h>
#include <tge/graphics/DepthBuffer.h>
#include <tge/graphics/Camera.h>
#include <tge/math/Vector.h>
#include <d3d11.h>
#include <tge/graphics/FullscreenEffect.h>

namespace Tga
{
    struct UILetterboxLayout
    {
        float drawW, drawH;   // scaled canvas size in screen pixels
        float offX, offY;     // letterbox offset
        float scale;
    };

    class UIViewportContext
    {
    public:
        void                Init();
        void                RecreateRenderTarget(Tga::Vector2f aRefRes);
        void                SetupUIIdPass(ID3D11Buffer* aIdConstantBuffer);
        void EndDrawUI(ID3D11Buffer* aOutlineConstantBuffer, FullscreenEffect& aOutlineEffect);
        void                ClearDepth();
		UILetterboxLayout   DrawLetterboxed() const;
        Tga::Vector2ui GetRefResAsUint() const;

        Tga::RenderTarget&  GetRenderTarget() { return myRenderTarget; }
        Tga::DepthBuffer&   GetDepthBuffer() { return myDepth; }
        Tga::RenderTarget&  GetIdTarget() { return myIdTarget; }
        Tga::Camera&        GetCamera() { return myCamera; }
        Tga::Vector2f       GetRefRes() const { return myLastRefRes; }

        void SetRefRes(const Tga::Vector2f aRefRes) { myLastRefRes = aRefRes; }

        //void EndDrawUINew(ID3D11Buffer* aOutlineConstantBuffer, FullscreenEffect& aOutlineEffect, Tga::RenderTarget* a3DBackgroundTarget);

    private:
        Tga::RenderTarget   myRenderTarget;
        Tga::DepthBuffer    myDepth;
        Tga::RenderTarget   myIdTarget;
        Tga::Camera         myCamera;
        Tga::Vector2f       myLastRefRes = { 1920.f, 1080.f };
    };
}
