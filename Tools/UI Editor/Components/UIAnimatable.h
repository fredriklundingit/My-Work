#pragma once
#include <tge/math/Color.h>


namespace Tga
{
    class UIAnimatable
    {
    public:
        virtual ~UIAnimatable() = default;
        virtual void SetColor(const Color& aColor) = 0;
        virtual void SetSize(Vector2f aSize) = 0;
        virtual void SetScale(Vector2f aScale) = 0;
        virtual void SetPosition(Vector2f aPosition) = 0;
        virtual void SetRotation(float aRotationDeg) = 0;
        virtual Color    GetColor()    const = 0;
        virtual Vector2f GetSize()     const = 0;
        virtual Vector2f GetScale()    const = 0;
        virtual Vector2f GetPosition() const = 0;
        virtual float    GetRotation() const = 0;
    };
}