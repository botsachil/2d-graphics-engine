#include "include/GShader.h"
#include "include/GBitmap.h"
#include "include/GMatrix.h"
#include "include/GPoint.h"

#include <memory>
#include <cmath>
#include <algorithm>
#include <vector>

static int clamp_int(int x, int lo, int hi)
{
    return std::max(lo, std::min(x, hi));
}

static int repeat_int(int x, int n)
{
    int m = x % n;
    if (m < 0)
    {
        m += n;
    }
    return m;
}

static int mirror_int(int x, int n)
{
    if (n <= 1)
    {
        return 0;
    }

    int period = 2 * n;
    int m = x % period;
    if (m < 0)
    {
        m += period;
    }

    if (m >= n)
    {
        m = period - 1 - m;
    }
    return m;
}

static float repeat_unit(float t)
{
    t = t - std::floor(t);
    if (t < 0)
    {
        t += 1.0f;
    }
    return t;
}

static float mirror_unit(float t)
{
    float m = std::fmod(t, 2.0f);
    if (m < 0)
    {
        m += 2.0f;
    }

    if (m > 1.0f)
    {
        m = 2.0f - m;
    }
    return m;
}

class MyShaderContext : public GShader::Context
{
public:
    MyShaderContext(const GBitmap &bitmap, const GMatrix &inverse, GTileMode mode)
        : fBitmap(bitmap), fInverse(inverse), fMode(mode) {}

    void shadeRow(int x, int y, int count, GPixel row[]) override
    {
        for (int i = 0; i < count; ++i)
        {
            GPoint p = {
                x + i + 0.5f,
                y + 0.5f};

            p = fInverse * p;

            int px = (int)std::floor(p.x);
            int py = (int)std::floor(p.y);

            switch (fMode)
            {
            case GTileMode::kClamp:
                px = clamp_int(px, 0, fBitmap.width() - 1);
                py = clamp_int(py, 0, fBitmap.height() - 1);
                break;

            case GTileMode::kRepeat:
                px = repeat_int(px, fBitmap.width());
                py = repeat_int(py, fBitmap.height());
                break;

            case GTileMode::kMirror:
                px = mirror_int(px, fBitmap.width());
                py = mirror_int(py, fBitmap.height());
                break;
            }

            row[i] = *fBitmap.getAddr(px, py);
        }
    }

private:
    GBitmap fBitmap;
    GMatrix fInverse;
    GTileMode fMode;
};

class MyShader : public GShader
{
public:
    MyShader(const GBitmap &bitmap, const GMatrix &localMatrix, GTileMode mode)
        : fBitmap(bitmap), fLocalMatrix(localMatrix), fMode(mode) {}

    bool isOpaque() override
    {
        return fBitmap.isOpaque();
    }

    std::unique_ptr<Context> makeContext(const GMatrix &ctm) override
    {
        GMatrix combined = GMatrix::Concat(ctm, fLocalMatrix);

        auto inverse = combined.invert();

        if (!inverse.has_value())
        {
            return nullptr;
        }

        return std::make_unique<MyShaderContext>(
            fBitmap,
            inverse.value(),
            fMode);
    }

private:
    GBitmap fBitmap;
    GMatrix fLocalMatrix;
    GTileMode fMode;
};

std::shared_ptr<GShader> GShader::Bitmap(
    const GBitmap &bitmap,
    const GMatrix &localMatrix,
    GTileMode mode)
{
    if (bitmap.width() <= 0 || bitmap.height() <= 0)
    {
        return nullptr;
    }

    return std::make_shared<MyShader>(bitmap, localMatrix, mode);
}

class MyGradientContext : public GShader::Context
{
public:
    MyGradientContext(const std::vector<GColor> &colors,
                      const GMatrix &inverse,
                      bool constant,
                      GTileMode mode)
        : fColors(colors), fInverse(inverse),
          fConstant(constant), fMode(mode) {}

    void shadeRow(int x, int y, int count, GPixel row[]) override
    {
        for (int i = 0; i < count; ++i)
        {
            float t = 0;

            if (!fConstant)
            {
                GPoint p = {(float)x + i + 0.5f,
                            (float)y + 0.5f};
                p = fInverse * p;
                t = p.x;

                switch (fMode)
                {
                case GTileMode::kClamp:
                    t = std::clamp(t, 0.0f, 1.0f);
                    break;

                case GTileMode::kRepeat:
                    t = repeat_unit(t);
                    break;

                case GTileMode::kMirror:
                    t = mirror_unit(t);
                    break;
                }
            }

            float position = t * (fColors.size() - 1);
            int index = std::min((int)position,
                                 (int)fColors.size() - 1);
            int next = std::min(index + 1,
                                (int)fColors.size() - 1);
            float fraction = position - index;

            GColor a = fColors[index];
            GColor b = fColors[next];

            float alpha = a.a + (b.a - a.a) * fraction;
            float red = a.r + (b.r - a.r) * fraction;
            float green = a.g + (b.g - a.g) * fraction;
            float blue = a.b + (b.b - a.b) * fraction;

            unsigned A = (unsigned)(alpha * 255 + 0.5f);
            unsigned R = (unsigned)(red * alpha * 255 + 0.5f);
            unsigned G = (unsigned)(green * alpha * 255 + 0.5f);
            unsigned B = (unsigned)(blue * alpha * 255 + 0.5f);

            row[i] = GPixel_PackARGB(A, R, G, B);
        }
    }

private:
    std::vector<GColor> fColors;
    GMatrix fInverse;
    bool fConstant;
    GTileMode fMode;
};

class MyGradient : public GShader
{
public:
    MyGradient(GPoint p0, GPoint p1,
               const GColor colors[], int count, GTileMode mode)
        : fP0(p0), fP1(p1),
          fColors(colors, colors + count), fMode(mode) {}

    bool isOpaque() override
    {
        for (const GColor &c : fColors)
        {
            if (c.a < 1.0f)
            {
                return false;
            }
        }
        return true;
    }

    std::unique_ptr<Context> makeContext(
        const GMatrix &ctm) override
    {
        float dx = fP1.x - fP0.x;
        float dy = fP1.y - fP0.y;

        bool constant = fColors.size() == 1 ||
                        (dx == 0 && dy == 0);

        GMatrix local(
            GVector{dx, dy},
            GVector{-dy, dx},
            GVector{fP0.x, fP0.y});

        if (constant)
        {
            return std::make_unique<MyGradientContext>(
                fColors, GMatrix(), true, fMode);
        }

        GMatrix combined = GMatrix::Concat(ctm, local);
        auto inverse = combined.invert();

        if (!inverse.has_value())
        {
            return nullptr;
        }

        return std::make_unique<MyGradientContext>(
            fColors, inverse.value(), false, fMode);
    }

private:
    GPoint fP0, fP1;
    std::vector<GColor> fColors;
    GTileMode fMode;
};

std::shared_ptr<GShader> GShader::LinearGradient(
    GPoint p0, GPoint p1,
    const GColor colors[], int count, GTileMode mode)
{
    if (count < 1 || colors == nullptr)
    {
        return nullptr;
    }

    return std::make_shared<MyGradient>(
        p0, p1, colors, count, mode);
}

class MyModAlphaContext : public GShader::Context
{
public:
    MyModAlphaContext(std::unique_ptr<GShader::Context> context,
                      float alpha)
        : fContext(std::move(context)), fAlpha(alpha) {}

    void shadeRow(int x, int y, int count, GPixel row[]) override
    {
        fContext->shadeRow(x, y, count, row);

        for (int i = 0; i < count; ++i)
        {
            GPixel p = row[i];

            unsigned a = (unsigned)(GPixel_GetA(p) * fAlpha + 0.5f);
            unsigned r = (unsigned)(GPixel_GetR(p) * fAlpha + 0.5f);
            unsigned g = (unsigned)(GPixel_GetG(p) * fAlpha + 0.5f);
            unsigned b = (unsigned)(GPixel_GetB(p) * fAlpha + 0.5f);

            row[i] = GPixel_PackARGB(a, r, g, b);
        }
    }

private:
    std::unique_ptr<GShader::Context> fContext;
    float fAlpha;
};

class MyModAlpha : public GShader
{
public:
    MyModAlpha(std::shared_ptr<GShader> shader, float alpha)
        : fShader(shader), fAlpha(alpha) {}

    bool isOpaque() override
    {
        return fAlpha >= 1.0f && fShader->isOpaque();
    }

    std::unique_ptr<Context> makeContext(const GMatrix &ctm) override
    {
        auto context = fShader->makeContext(ctm);

        if (!context)
        {
            return nullptr;
        }

        return std::make_unique<MyModAlphaContext>(
            std::move(context), fAlpha);
    }

private:
    std::shared_ptr<GShader> fShader;
    float fAlpha;
};

std::shared_ptr<GShader> GShader::ModAlpha(
    std::shared_ptr<GShader> base, float alphaScale)
{
    if (!base)
    {
        return nullptr;
    }

    return std::make_shared<MyModAlpha>(base, alphaScale);
}

static int div255(int x)
{
    return (x + 127) / 255;
}

static GPixel blendShaderPixel(GPixel src, GPixel dst, GBlendMode mode)
{
    if (mode == GBlendMode::kClear)
    {
        return 0;
    }

    if (mode == GBlendMode::kSrc)
    {
        return src;
    }

    if (mode == GBlendMode::kDst)
    {
        return dst;
    }

    if (mode == GBlendMode::kModulate)
    {
        unsigned sa = GPixel_GetA(src);
        unsigned sr = GPixel_GetR(src);
        unsigned sg = GPixel_GetG(src);
        unsigned sb = GPixel_GetB(src);

        unsigned da = GPixel_GetA(dst);
        unsigned dr = GPixel_GetR(dst);
        unsigned dg = GPixel_GetG(dst);
        unsigned db = GPixel_GetB(dst);

        unsigned a = div255(sa * da);
        unsigned r = div255(sr * dr);
        unsigned g = div255(sg * dg);
        unsigned b = div255(sb * db);

        return GPixel_PackARGB(a, r, g, b);
    }

    if (mode == GBlendMode::kScreen)
    {
        unsigned sa = GPixel_GetA(src);
        unsigned sr = GPixel_GetR(src);
        unsigned sg = GPixel_GetG(src);
        unsigned sb = GPixel_GetB(src);

        unsigned da = GPixel_GetA(dst);
        unsigned dr = GPixel_GetR(dst);
        unsigned dg = GPixel_GetG(dst);
        unsigned db = GPixel_GetB(dst);

        unsigned a = 255 - div255((255 - sa) * (255 - da));
        unsigned r = 255 - div255((255 - sr) * (255 - dr));
        unsigned g = 255 - div255((255 - sg) * (255 - dg));
        unsigned b = 255 - div255((255 - sb) * (255 - db));

        return GPixel_PackARGB(a, r, g, b);
    }

    if (mode == GBlendMode::kDarken)
    {
        unsigned sa = GPixel_GetA(src);
        unsigned sr = GPixel_GetR(src);
        unsigned sg = GPixel_GetG(src);
        unsigned sb = GPixel_GetB(src);

        unsigned da = GPixel_GetA(dst);
        unsigned dr = GPixel_GetR(dst);
        unsigned dg = GPixel_GetG(dst);
        unsigned db = GPixel_GetB(dst);

        unsigned a = sa + da - div255(sa * da);
        unsigned r = sr + dr - std::max(div255(sr * da), div255(dr * sa));
        unsigned g = sg + dg - std::max(div255(sg * da), div255(dg * sa));
        unsigned b = sb + db - std::max(div255(sb * da), div255(db * sa));

        return GPixel_PackARGB(a, r, g, b);
    }

    if (mode == GBlendMode::kLighten)
    {
        unsigned sa = GPixel_GetA(src);
        unsigned sr = GPixel_GetR(src);
        unsigned sg = GPixel_GetG(src);
        unsigned sb = GPixel_GetB(src);

        unsigned da = GPixel_GetA(dst);
        unsigned dr = GPixel_GetR(dst);
        unsigned dg = GPixel_GetG(dst);
        unsigned db = GPixel_GetB(dst);

        unsigned a = sa + da - div255(sa * da);
        unsigned r = sr + dr - std::min(div255(sr * da), div255(dr * sa));
        unsigned g = sg + dg - std::min(div255(sg * da), div255(dg * sa));
        unsigned b = sb + db - std::min(div255(sb * da), div255(db * sa));

        return GPixel_PackARGB(a, r, g, b);
    }

    int sa = GPixel_GetA(src);
    int sr = GPixel_GetR(src);
    int sg = GPixel_GetG(src);
    int sb = GPixel_GetB(src);

    int da = GPixel_GetA(dst);
    int dr = GPixel_GetR(dst);
    int dg = GPixel_GetG(dst);
    int db = GPixel_GetB(dst);

    if (mode == GBlendMode::kSrcOver && sa == 255)
    {
        return src;
    }

    if (mode == GBlendMode::kSrcOver && sa == 0)
    {
        return dst;
    }

    int fs = 0;
    int fd = 0;

    switch (mode)
    {
    case GBlendMode::kSrcOver:
        fs = 255;
        fd = 255 - sa;
        break;

    case GBlendMode::kDstOver:
        fs = 255 - da;
        fd = 255;
        break;

    case GBlendMode::kSrcIn:
        fs = da;
        fd = 0;
        break;

    case GBlendMode::kDstIn:
        fs = 0;
        fd = sa;
        break;

    case GBlendMode::kSrcOut:
        fs = 255 - da;
        fd = 0;
        break;

    case GBlendMode::kDstOut:
        fs = 0;
        fd = 255 - sa;
        break;

    case GBlendMode::kSrcATop:
        fs = da;
        fd = 255 - sa;
        break;

    case GBlendMode::kDstATop:
        fs = 255 - da;
        fd = sa;
        break;

    case GBlendMode::kXor:
        fs = 255 - da;
        fd = 255 - sa;
        break;

    default:
        break;
    }

    int a = div255(sa * fs) + div255(da * fd);
    int r = div255(sr * fs) + div255(dr * fd);
    int g = div255(sg * fs) + div255(dg * fd);
    int b = div255(sb * fs) + div255(db * fd);

    return GPixel_PackARGB(a, r, g, b);
}

class BlendShader : public GShader
{
public:
    BlendShader(std::shared_ptr<GShader> src,
                std::shared_ptr<GShader> dst,
                GBlendMode mode)
        : fSrc(std::move(src)),
          fDst(std::move(dst)),
          fMode(mode) {}

    bool isOpaque() override
    {
        return false;
    }

    class BlendContext : public GShader::Context
    {
    public:
        BlendContext(std::unique_ptr<GShader::Context> src,
                     std::unique_ptr<GShader::Context> dst,
                     GBlendMode mode)
            : fSrc(std::move(src)),
              fDst(std::move(dst)),
              fMode(mode) {}

        void shadeRow(int x, int y, int count,
                      GPixel row[]) override
        {
            std::vector<GPixel> srcRow(count);
            std::vector<GPixel> dstRow(count);

            fSrc->shadeRow(x, y, count, srcRow.data());
            fDst->shadeRow(x, y, count, dstRow.data());

            for (int i = 0; i < count; ++i)
            {
                row[i] = blendShaderPixel(
                    srcRow[i], dstRow[i], fMode);
            }
        }

    private:
        std::unique_ptr<GShader::Context> fSrc;
        std::unique_ptr<GShader::Context> fDst;
        GBlendMode fMode;
    };

    std::unique_ptr<Context> makeContext(
        const GMatrix &ctm) override
    {
        auto srcContext = fSrc->makeContext(ctm);
        auto dstContext = fDst->makeContext(ctm);

        if (!srcContext || !dstContext)
        {
            return nullptr;
        }

        return std::make_unique<BlendContext>(
            std::move(srcContext),
            std::move(dstContext),
            fMode);
    }

private:
    std::shared_ptr<GShader> fSrc;
    std::shared_ptr<GShader> fDst;
    GBlendMode fMode;
};

std::shared_ptr<GShader> GShader::Blend(std::shared_ptr<GShader> src, std::shared_ptr<GShader> dst, GBlendMode mode)
{
    if (!src || !dst)
    {
        return nullptr;
    }
    return std::make_shared<BlendShader>(std::move(src), std::move(dst), mode);
}

static GMatrix triangleMatrix(const GPoint p[3])
{
    return GMatrix(
        GVector{p[1].x - p[0].x, p[1].y - p[0].y},
        GVector{p[2].x - p[0].x, p[2].y - p[0].y},
        GVector{p[0].x, p[0].y});
}

class TriangleColorShader : public GShader
{
public:
    TriangleColorShader(const GPoint pts[3],
                        const GColor colors[3])
    {
        for (int i = 0; i < 3; ++i)
        {
            fPts[i] = pts[i];
            fColors[i] = colors[i];
        }
    }

    bool isOpaque() override
    {
        return fColors[0].a >= 1 &&
               fColors[1].a >= 1 &&
               fColors[2].a >= 1;
    }

    class TriangleContext : public GShader::Context
    {
    public:
        TriangleContext(const GMatrix &inverse,
                        const GColor colors[3])
            : fInverse(inverse)
        {
            for (int i = 0; i < 3; ++i)
            {
                fColors[i] = colors[i];
            }
        }

        void shadeRow(int x, int y, int count,
                      GPixel row[]) override
        {
            for (int i = 0; i < count; ++i)
            {
                GPoint p = fInverse * GPoint{
                                          x + i + 0.5f,
                                          y + 0.5f};

                float u = p.x;
                float v = p.y;
                float w = 1.0f - u - v;

                float a = w * fColors[0].a +
                          u * fColors[1].a +
                          v * fColors[2].a;

                float r = w * fColors[0].r +
                          u * fColors[1].r +
                          v * fColors[2].r;

                float g = w * fColors[0].g +
                          u * fColors[1].g +
                          v * fColors[2].g;

                float b = w * fColors[0].b +
                          u * fColors[1].b +
                          v * fColors[2].b;

                a = std::clamp(a, 0.0f, 1.0f);
                r = std::clamp(r, 0.0f, 1.0f);
                g = std::clamp(g, 0.0f, 1.0f);
                b = std::clamp(b, 0.0f, 1.0f);

                row[i] = GPixel_PackARGB(
                    (unsigned)(a * 255 + 0.5f),
                    (unsigned)(r * a * 255 + 0.5f),
                    (unsigned)(g * a * 255 + 0.5f),
                    (unsigned)(b * a * 255 + 0.5f));
            }
        }

    private:
        GMatrix fInverse;
        GColor fColors[3];
    };

    std::unique_ptr<Context> makeContext(
        const GMatrix &ctm) override
    {
        GMatrix local = triangleMatrix(fPts);
        GMatrix combined = GMatrix::Concat(ctm, local);

        auto inverse = combined.invert();

        if (!inverse.has_value())
        {
            return nullptr;
        }

        return std::make_unique<TriangleContext>(
            inverse.value(), fColors);
    }

private:
    GPoint fPts[3];
    GColor fColors[3];
};

std::shared_ptr<GShader> MakeTriangleColorShader(
    const GPoint pts[3],
    const GColor colors[3])
{
    return std::make_shared<TriangleColorShader>(
        pts, colors);
}

class TriangleTextureShader : public GShader
{
public:
    TriangleTextureShader(const GPoint verts[3],
                          const GPoint texs[3],
                          GShader *base)
        : fBase(base)
    {
        for (int i = 0; i < 3; ++i)
        {
            fVerts[i] = verts[i];
            fTexs[i] = texs[i];
        }
    }

    bool isOpaque() override
    {
        return fBase->isOpaque();
    }

    std::unique_ptr<Context> makeContext(
        const GMatrix &ctm) override
    {
        GMatrix vertexMatrix = triangleMatrix(fVerts);
        GMatrix textureMatrix = triangleMatrix(fTexs);

        auto textureInverse = textureMatrix.invert();

        if (!textureInverse.has_value())
        {
            return nullptr;
        }

        GMatrix textureToVertex = GMatrix::Concat(
            vertexMatrix, textureInverse.value());

        GMatrix adjustedCTM = GMatrix::Concat(
            ctm, textureToVertex);

        return fBase->makeContext(adjustedCTM);
    }

private:
    GPoint fVerts[3];
    GPoint fTexs[3];
    GShader *fBase;
};

std::shared_ptr<GShader> MakeTriangleTextureShader(
    const GPoint verts[3],
    const GPoint texs[3],
    GShader *base)
{
    if (!base)
    {
        return nullptr;
    }

    return std::make_shared<TriangleTextureShader>(
        verts, texs, base);
}
