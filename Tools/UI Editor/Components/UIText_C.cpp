#include "stdafx.h"
#include "UIText_C.h"
#include <tge/engine.h>
#include <tge/text/TextService.h>
#include "tge/ui/UIUtilities.h"

void UIText_C::Setup(const Tga::UITextData& aTextData, const Tga::UITransformData& aTransformData)
{
    Tga::TextService& textService = Tga::Engine::GetInstance()->GetTextService();
    myFont = textService.GetOrLoad(
        aTextData.fontPath.IsEmpty() ? "Text/arial.ttf" : aTextData.fontPath.GetString(),
        aTextData.fontSize,
        0);

    mySharedData.myTexture = textService.GetFontTexture(myFont);

    myTextData = aTextData;
    myTransformData = aTransformData;
    mySharedData.isBillboard = false;
    mySharedData.blendState = Tga::BlendState::AlphaBlend;
    mySharedData.rasterizerState = Tga::RasterizerState::NoFaceCulling;
    mySharedData.depthStencilState = Tga::DepthStencilState::Off;
    mySharedData.samplerFilter = Tga::SamplerFilter::Bilinear;

    myLayoutDirty = true;
    myLastWorldPos = {};
    myLastWorldRot = std::numeric_limits<float>::max(); // force first rebuild
}

const Tga::TextureResource* UIText_C::GetFontTexture() const
{
    Tga::TextService& textService = Tga::Engine::GetInstance()->GetTextService();
    const Tga::TextureResource* fontTexture = textService.GetFontTexture(myFont);

    return fontTexture;
}

void UIText_C::SetText(const std::string& aText)
{
    if (myTextData.text == aText) return;
    myTextData.text = aText;
    myLayoutDirty = true;
}

void UIText_C::SetColor(const Tga::Color& aColor)
{
    myTextData.color = aColor;
    for (auto& inst : myGlyphInstances)
    {
        inst.myColor = aColor;
    }
}

void UIText_C::SetSize(const Tga::Vector2f aSize)
{
    myTransformData.size = aSize;
    myLayoutDirty = true;
}

void UIText_C::SetScale(const Tga::Vector2f aScale)
{
    myAnimatedScale = aScale;
}

void UIText_C::SetPosition(const Tga::Vector2f aPosition)
{
    myAnimatedOffset = aPosition;
}

void UIText_C::SetRotation(const float aDeg)
{
    myAnimatedRotation = aDeg;
}

void UIText_C::SetVisible(const bool aVisible)
{
    myTransformData.visible = aVisible;
}

void UIText_C::Update(float)
{

    if (!myTransformData.visible)
    {
        myGlyphInstances.clear();
        return;
    }

    if (myLayoutDirty)
    {
        BakeLayout();
        myLayoutDirty = false;
        myLastWorldRot = std::numeric_limits<float>::max();
    }

    const Tga::Vector3f worldPos = NCE::GetUIWorldPosition(myGameObject);
    const float worldRot = NCE::GetUIWorldRotationDeg(myGameObject);

    const bool posChanged = std::abs(worldPos.x - myLastWorldPos.x) > 0.001f || std::abs(worldPos.y - myLastWorldPos.y) > 0.001f;
    const bool rotChanged = std::abs(worldRot - myLastWorldRot) > 0.001f;

    // Check animated value changes
    const bool animChanged = myAnimatedScale != myLastAnimatedScale
        || myAnimatedOffset != myLastAnimatedOffset
        || myAnimatedRotation != myLastAnimatedRotation;

    if (!posChanged && !rotChanged && !animChanged)
    {
        return;
    }

    myLastWorldPos = worldPos;
    myLastWorldRot = worldRot;
    myLastAnimatedScale = myAnimatedScale;
    myLastAnimatedOffset = myAnimatedOffset;
    myLastAnimatedRotation = myAnimatedRotation;

    RebuildTransforms();
}

void UIText_C::BakeLayout()
{
    myBakedGlyphs.clear();
    if (myTextData.text.empty() || !myFont.myData)
    {
        return;
    }

    const Tga::TextService& textService = Tga::Engine::GetInstance()->GetTextService();
    std::vector<Tga::TextService::GlyphInfo> glyphs;
    const float totalWidth = textService.GetGlyphLayout(myFont, myTextData.text, myTextData.fontSize, glyphs, myTextData.scale);

    float alignOffsetX = 0.f;
    if (myTextData.alignment == Tga::UITextAlignment::Center)
    {
        alignOffsetX = -totalWidth * 0.5f;
    }
    else if (myTextData.alignment == Tga::UITextAlignment::Left)
    {
        alignOffsetX = -totalWidth;
    }
    else if (myTextData.alignment == Tga::UITextAlignment::Right)
    {
        alignOffsetX = 0.f;
    }

    const float pivotOffsetX = -myTransformData.size.x * (myTransformData.pivot.x - 0.5f);
    const float pivotOffsetY = myTransformData.size.y * (myTransformData.pivot.y - 0.5f);

    for (const auto& glyph : glyphs)
    {
        BakedGlyph baked;
        baked.localOffset = {
            alignOffsetX + pivotOffsetX + glyph.position.x,
            pivotOffsetY + glyph.position.y
        };
        baked.size = glyph.size;
        baked.uvStart = glyph.uvStart;
        baked.uvEnd = glyph.uvEnd;
        myBakedGlyphs.push_back(baked);
    }

    myGlyphInstances.resize(myBakedGlyphs.size());
}

void UIText_C::RebuildTransforms()
{
    const float totalRotDeg = myLastWorldRot + myAnimatedRotation;
    const float worldRotRad = totalRotDeg * (FMath::Pi / 180.f);
    const float cosR = std::cos(worldRotRad);
    const float sinR = std::sin(worldRotRad);

    for (size_t i = 0; i < myBakedGlyphs.size(); i++)
    {
        const auto& [localOffset, size, uvStart, uvEnd] = myBakedGlyphs[i];

        const float scaledX = localOffset.x * myAnimatedScale.x;
        const float scaledY = localOffset.y * myAnimatedScale.y;

        const float rotatedX = scaledX * cosR - scaledY * sinR;
        const float rotatedY = scaledX * sinR + scaledY * cosR;

        Tga::TRS trs;
        trs.translation = {
            myLastWorldPos.x + rotatedX + myAnimatedOffset.x,
            myLastWorldPos.y + rotatedY + myAnimatedOffset.y,
            static_cast<float>(myTransformData.sortOrder) * 0.1f
        };
        trs.rotation = { 0.f, 0.f, totalRotDeg };
        trs.scale = { myAnimatedScale.x, myAnimatedScale.y, 1.f };

        myGlyphInstances[i].myTransform = Tga::SpriteTransformFromTRS(trs, size, { 0.f, 1.f });
        myGlyphInstances[i].myColor = myTextData.color;
        myGlyphInstances[i].myTextureRect = {
            uvStart.x, uvStart.y,
            uvEnd.x,   uvEnd.y
        };
    }
}