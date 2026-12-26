#include "include/GCanvas.h"
#include "include/GBitmap.h"
#include "include/GColor.h"
#include "include/GPaint.h"
#include "include/GPixel.h"
#include "include/GRect.h"
#include "include/GShader.h"
#include "include/GPath.h"

#include <memory>
#include <cmath>
#include <algorithm>
#include <vector>

std::shared_ptr<GShader> MakeTriangleColorShader(
    const GPoint pts[3],
    const GColor colors[3]);

std::shared_ptr<GShader> MakeTriangleTextureShader(
    const GPoint verts[3],
    const GPoint texs[3],
    GShader *base);

static GPoint evalQuad(const GPoint pts[3], float t)
{
    float u = 1.0f - t;

    return {
        u * u * pts[0].x + 2 * u * t * pts[1].x + t * t * pts[2].x,
        u * u * pts[0].y + 2 * u * t * pts[1].y + t * t * pts[2].y};
}

static GPoint evalCubic(const GPoint pts[4], float t)
{
    float u = 1.0f - t;

    return {
        u * u * u * pts[0].x + 3 * u * u * t * pts[1].x + 3 * u * t * t * pts[2].x + t * t * t * pts[3].x,

        u * u * u * pts[0].y + 3 * u * u * t * pts[1].y + 3 * u * t * t * pts[2].y + t * t * t * pts[3].y};
}

static GPoint quadPoint(const GPoint q[4], float u, float v)
{
    float a = (1 - u) * (1 - v);
    float b = u * (1 - v);
    float c = u * v;
    float d = (1 - u) * v;

    return {
        a * q[0].x + b * q[1].x + c * q[2].x + d * q[3].x,
        a * q[0].y + b * q[1].y + c * q[2].y + d * q[3].y};
}

static GColor quadColor(const GColor q[4], float u, float v)
{
    float a = (1 - u) * (1 - v);
    float b = u * (1 - v);
    float c = u * v;
    float d = (1 - u) * v;

    return {
        a * q[0].r + b * q[1].r + c * q[2].r + d * q[3].r,
        a * q[0].g + b * q[1].g + c * q[2].g + d * q[3].g,
        a * q[0].b + b * q[1].b + c * q[2].b + d * q[3].b,
        a * q[0].a + b * q[1].a + c * q[2].a + d * q[3].a};
}

class MyCanvas : public GCanvas
{
public:
    void drawMesh(const GPoint verts[],
                  const GColor colors[],
                  const GPoint texs[],
                  int count,
                  const int indices[],
                  const GPaint &paint) override
    {
        for (int i = 0; i < count; ++i)
        {
            int idx0;

            if (indices != nullptr)
            {
                idx0 = indices[i * 3];
            }
            else
            {
                idx0 = i * 3;
            }

            int idx1;
            if (indices != nullptr)
            {
                idx1 = indices[i * 3 + 1];
            }
            else
            {
                idx1 = i * 3 + 1;
            }

            int idx2;
            if (indices != nullptr)
            {
                idx2 = indices[i * 3 + 2];
            }
            else
            {
                idx2 = i * 3 + 2;
            }

            GPoint triangle[3] = {
                verts[idx0],
                verts[idx1],
                verts[idx2]};

            if (colors == nullptr && texs == nullptr)
            {
                drawConvexPolygon(triangle, 3, paint);
                continue;
            }

            GPaint meshPaint = paint;

            std::shared_ptr<GShader> colorShader;
            std::shared_ptr<GShader> textureShader;

            if (colors != nullptr)
            {
                GColor triangleColors[3] = {
                    colors[idx0],
                    colors[idx1],
                    colors[idx2]};

                colorShader = MakeTriangleColorShader(
                    triangle, triangleColors);
            }

            if (texs != nullptr && paint.peekShader() != nullptr)
            {
                GPoint triangleTexs[3] = {
                    texs[idx0],
                    texs[idx1],
                    texs[idx2]};

                textureShader = MakeTriangleTextureShader(
                    triangle,
                    triangleTexs,
                    paint.peekShader());
            }

            if (colorShader && textureShader)
            {
                meshPaint.setShader(GShader::Blend(
                    colorShader,
                    textureShader,
                    GBlendMode::kModulate));
            }
            else if (colorShader)
            {
                meshPaint.setShader(colorShader);
            }
            else if (textureShader)
            {
                meshPaint.setShader(textureShader);
            }

            drawConvexPolygon(triangle, 3, meshPaint);
        }
    }

    void drawQuad(const GPoint verts[4], const GColor colors[4],
                  const GPoint texs[4], int level,
                  const GPaint &paint) override
    {
        if (level < 0)
        {
            return;
        }

        int n = level + 1;

        for (int row = 0; row < n; ++row)
        {
            for (int col = 0; col < n; ++col)
            {
                float u0 = (float)col / n;
                float v0 = (float)row / n;
                float u1 = (float)(col + 1) / n;
                float v1 = (float)(row + 1) / n;

                GPoint points[4] = {
                    quadPoint(verts, u0, v0),
                    quadPoint(verts, u1, v0),
                    quadPoint(verts, u1, v1),
                    quadPoint(verts, u0, v1)};

                GColor subColors[4];
                GPoint subTexs[4];

                if (colors != nullptr)
                {
                    subColors[0] = quadColor(colors, u0, v0);
                    subColors[1] = quadColor(colors, u1, v0);
                    subColors[2] = quadColor(colors, u1, v1);
                    subColors[3] = quadColor(colors, u0, v1);
                }

                if (texs != nullptr)
                {
                    subTexs[0] = quadPoint(texs, u0, v0);
                    subTexs[1] = quadPoint(texs, u1, v0);
                    subTexs[2] = quadPoint(texs, u1, v1);
                    subTexs[3] = quadPoint(texs, u0, v1);
                }

                int indices[6] = {0, 1, 2, 0, 2, 3};

                drawMesh(
                    points,
                    colors ? subColors : nullptr,
                    texs ? subTexs : nullptr,
                    2,
                    indices,
                    paint);
            }
        }
    }

    void drawPath(const GPath &path, const GPaint &paint) override
    {
        struct Edge
        {
            GPoint a, b;
            int winding;
        };

        std::vector<Edge> edges;
        GPath::Edger edger(path);
        GPoint pts[GPath::kMaxNextPoints];

        auto addEdge = [&](GPoint a, GPoint b)
        {
            GPoint line[2] = {a, b};
            fCTM.mapPoints(line, 2);

            if (line[0].y == line[1].y)
            {
                return;
            }

            int winding = line[0].y < line[1].y ? 1 : -1;

            if (line[0].y > line[1].y)
            {
                std::swap(line[0], line[1]);
            }

            edges.push_back({line[0], line[1], winding});
        };

        while (auto verb = edger.next(pts))
        {
            if (*verb == GPathVerb::kLine)
            {
                addEdge(pts[0], pts[1]);
            }
            else if (*verb == GPathVerb::kQuad)
            {
                const int steps = 32;
                GPoint prev = pts[0];

                for (int i = 1; i <= steps; ++i)
                {
                    float t = (float)i / steps;
                    GPoint curr = evalQuad(pts, t);

                    addEdge(prev, curr);
                    prev = curr;
                }
            }
            else if (*verb == GPathVerb::kCubic)
            {
                const int steps = 48;
                GPoint prev = pts[0];

                for (int i = 1; i <= steps; ++i)
                {
                    float t = (float)i / steps;
                    GPoint curr = evalCubic(pts, t);

                    addEdge(prev, curr);
                    prev = curr;
                }
            }
        }

        if (edges.empty())
        {
            return;
        }

        std::unique_ptr<GShader::Context> shaderContext;

        if (paint.peekShader() != nullptr)
        {
            shaderContext = paint.peekShader()->makeContext(fCTM);
            if (!shaderContext)
            {
                return;
            }
            fShaderStorage.resize(fDevice.width());
        }

        GPixel solidPixel = colorToPixel(paint.color());

        float minY = edges[0].a.y;
        float maxY = edges[0].b.y;

        for (const Edge &e : edges)
        {
            minY = std::min(minY, e.a.y);
            maxY = std::max(maxY, e.b.y);
        }

        int top = std::max(0, (int)std::ceil(minY - 0.5f));
        int bottom = std::min(fDevice.height(),
                              (int)std::ceil(maxY - 0.5f));

        struct Crossing
        {
            float x;
            int winding;
        };

        std::vector<Crossing> crossings;
        crossings.reserve(edges.size());

        for (int y = top; y < bottom; ++y)
        {
            float scanY = y + 0.5f;
            crossings.clear();
            for (const Edge &e : edges)
            {
                if (scanY >= e.a.y && scanY < e.b.y)
                {
                    float t = (scanY - e.a.y) /
                              (e.b.y - e.a.y);

                    float x = e.a.x +
                              t * (e.b.x - e.a.x);

                    crossings.push_back({x, e.winding});
                }
            }

            std::sort(crossings.begin(), crossings.end(),
                      [](const Crossing &a, const Crossing &b)
                      {
                          return a.x < b.x;
                      });

            int winding = 0;
            float startX = 0;

            for (const Crossing &c : crossings)
            {
                if (winding != 0)
                {
                    int left = std::max(
                        0, (int)std::ceil(startX - 0.5f));

                    int right = std::min(
                        fDevice.width(),
                        (int)std::ceil(c.x - 0.5f));

                    if (left < right)
                    {
                        int count = right - left;
                        GPixel *dst = fDevice.getAddr(left, y);

                        if (shaderContext)
                        {
                            shaderContext->shadeRow(
                                left, y, count,
                                fShaderStorage.data());

                            for (int i = 0; i < count; ++i)
                            {
                                GPixel src = fShaderStorage[i];
                                dst[i] = blendPixel(
                                    src, dst[i], paint.blendMode());
                            }
                        }
                        else
                        {
                            for (int i = 0; i < count; ++i)
                            {
                                dst[i] = blendPixel(
                                    solidPixel, dst[i],
                                    paint.blendMode());
                            }
                        }
                    }
                }

                winding += c.winding;
                startX = c.x;
            }
        }
    }

    static int div255(int x)
    {
        return (x + 127) / 255;
    }

    static GPixel colorToPixel(const GColor &c)
    {
        unsigned a = (unsigned)(c.a * 255 + 0.5f);
        unsigned r = (unsigned)(c.r * c.a * 255 + 0.5f);
        unsigned g = (unsigned)(c.g * c.a * 255 + 0.5f);
        unsigned b = (unsigned)(c.b * c.a * 255 + 0.5f);

        return GPixel_PackARGB(a, r, g, b);
    }

    static GPixel blendPixel(GPixel src, GPixel dst, GBlendMode mode)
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

    MyCanvas(const GBitmap &device)
        : fDevice(device)
    {
    }

    void clear(const GColor &color) override
    {
        GPixel pixel = colorToPixel(color);

        for (int y = 0; y < fDevice.height(); ++y)
        {
            GPixel *row = fDevice.getAddr(0, y);

            for (int x = 0; x < fDevice.width(); ++x)
            {
                row[x] = pixel;
            }
        }
    }

    void drawLine(GPoint a, GPoint b, const GPaint &paint) override
    {
        float dx = b.x - a.x;
        float dy = b.y - a.y;

        if (dx == 0 && dy == 0)
        {
            return;
        }

        if (paint.isHairline())
        {
            GPoint linePts[2] = {a, b};
            fCTM.mapPoints(linePts, 2);

            a = linePts[0];
            b = linePts[1];

            dx = b.x - a.x;
            dy = b.y - a.y;

            if (dx == 0 && dy == 0)
            {
                return;
            }

            std::unique_ptr<GShader::Context> shaderContext;

            if (paint.peekShader() != nullptr)
            {
                shaderContext = paint.peekShader()->makeContext(fCTM);

                if (shaderContext == nullptr)
                {
                    return;
                }
            }

            GPixel solidPixel = colorToPixel(paint.color());

            if (std::fabs(dx) > std::fabs(dy))
            {
                if (a.x > b.x)
                {
                    std::swap(a, b);
                }

                dx = b.x - a.x;
                dy = b.y - a.y;

                float slope = dy / dx;

                for (int x = std::max(0, (int)std::ceil(a.x - 0.5f));
                     x < std::min(fDevice.width(), (int)std::ceil(b.x - 0.5f));
                     ++x)
                {
                    float y = a.y + slope * (x + 0.5f - a.x);
                    int iy = (int)std::floor(y);

                    if (iy >= 0 && iy < fDevice.height())
                    {
                        GPixel *dst = fDevice.getAddr(x, iy);
                        GPixel src = solidPixel;

                        if (shaderContext != nullptr)
                        {
                            GPixel row[1];
                            shaderContext->shadeRow(x, iy, 1, row);
                            src = row[0];
                        }

                        if (paint.blendMode() == GBlendMode::kSrc ||
                            (paint.blendMode() == GBlendMode::kSrcOver &&
                             GPixel_GetA(src) == 255))
                        {
                            *dst = src;
                        }
                        else
                        {
                            *dst = blendPixel(src, *dst, paint.blendMode());
                        }
                    }
                }
            }
            else
            {
                if (a.y > b.y)
                {
                    std::swap(a, b);
                }

                dx = b.x - a.x;
                dy = b.y - a.y;

                float slope = dx / dy;

                for (int y = std::max(0, (int)std::ceil(a.y - 0.5f));
                     y < std::min(fDevice.height(), (int)std::ceil(b.y - 0.5f));
                     ++y)
                {
                    float x = a.x + slope * (y + 0.5f - a.y);
                    int ix = (int)std::floor(x);

                    if (ix >= 0 && ix < fDevice.width())
                    {
                        GPixel *dst = fDevice.getAddr(ix, y);
                        GPixel src = solidPixel;

                        if (shaderContext != nullptr)
                        {
                            GPixel row[1];
                            shaderContext->shadeRow(ix, y, 1, row);
                            src = row[0];
                        }

                        if (paint.blendMode() == GBlendMode::kSrc ||
                            (paint.blendMode() == GBlendMode::kSrcOver &&
                             GPixel_GetA(src) == 255))
                        {
                            *dst = src;
                        }
                        else
                        {
                            *dst = blendPixel(src, *dst, paint.blendMode());
                        }
                    }
                }
            }

            return;
        }

        float length = std::sqrt(dx * dx + dy * dy);
        float halfWidth = paint.lineWidth() * 0.5f;

        float ux = dx / length;
        float uy = dy / length;

        float nx = -uy * halfWidth;
        float ny = ux * halfWidth;

        if (paint.capType() == GCapType::kSquare)
        {
            a.x -= ux * halfWidth;
            a.y -= uy * halfWidth;
            b.x += ux * halfWidth;
            b.y += uy * halfWidth;
        }

        if (paint.capType() == GCapType::kRound)
        {
            const int steps = 24;
            const float pi = 3.14159265358979323846f;

            std::vector<GPoint> pts;
            pts.reserve(2 * (steps + 1));

            float angle = std::atan2(uy, ux);

            for (int i = 0; i <= steps; ++i)
            {
                float theta = angle - pi * 0.5f + pi * i / steps;

                pts.push_back({b.x + std::cos(theta) * halfWidth,
                               b.y + std::sin(theta) * halfWidth});
            }

            for (int i = 0; i <= steps; ++i)
            {
                float theta = angle + pi * 0.5f + pi * i / steps;

                pts.push_back({a.x + std::cos(theta) * halfWidth,
                               a.y + std::sin(theta) * halfWidth});
            }

            drawConvexPolygon(pts.data(), (int)pts.size(), paint);
        }
        else
        {
            GPoint pts[4] = {
                {a.x + nx, a.y + ny},
                {b.x + nx, b.y + ny},
                {b.x - nx, b.y - ny},
                {a.x - nx, a.y - ny}};

            drawConvexPolygon(pts, 4, paint);
        }
    }

    void drawRect(const GRect &rect, const GPaint &paint) override
    {
        GPoint pts[4] = {
            {rect.left, rect.top},
            {rect.right, rect.top},
            {rect.right, rect.bottom},
            {rect.left, rect.bottom}};

        drawConvexPolygon(pts, 4, paint);
    }

    void drawConvexPolygon(
        const GPoint pts[],
        int count,
        const GPaint &paint) override
    {
        if (count < 3)
        {
            return;
        }

        fPointStorage.resize(count);
        fCTM.mapPoints(fPointStorage.data(), pts, count);

        std::unique_ptr<GShader::Context> shaderContext;

        if (paint.peekShader() != nullptr)
        {
            shaderContext = paint.peekShader()->makeContext(fCTM);

            if (shaderContext == nullptr)
            {
                return;
            }

            fShaderStorage.resize(fDevice.width());
        }

        GPixel solidPixel = colorToPixel(paint.color());

        bool shaderIsOpaque =
            paint.peekShader() != nullptr &&
            paint.peekShader()->isOpaque();

        bool solidIsOpaque =
            GPixel_GetA(solidPixel) == 255;

        float minY = fPointStorage[0].y;
        float maxY = fPointStorage[0].y;

        for (int i = 1; i < count; ++i)
        {
            minY = std::min(minY, fPointStorage[i].y);
            maxY = std::max(maxY, fPointStorage[i].y);
        }

        int top = std::max(
            0,
            (int)std::ceil(minY - 0.5f));

        int bottom = std::min(
            fDevice.height(),
            (int)std::ceil(maxY - 0.5f));

        if (top >= bottom)
        {
            return;
        }

        int rowCount = bottom - top;

        fLeftStorage.assign(rowCount, 1e30f);
        fRightStorage.assign(rowCount, -1e30f);

        for (int i = 0; i < count; ++i)
        {
            int j = (i + 1) % count;

            GPoint p0 = fPointStorage[i];
            GPoint p1 = fPointStorage[j];

            if (p0.y == p1.y)
            {
                continue;
            }

            if (p0.y > p1.y)
            {
                std::swap(p0, p1);
            }

            int yStart = std::max(
                top,
                (int)std::ceil(p0.y - 0.5f));

            int yEnd = std::min(
                bottom,
                (int)std::ceil(p1.y - 0.5f));

            if (yStart >= yEnd)
            {
                continue;
            }

            float slope =
                (p1.x - p0.x) /
                (p1.y - p0.y);

            float x =
                p0.x +
                ((yStart + 0.5f) - p0.y) * slope;

            for (int y = yStart; y < yEnd; ++y)
            {
                int index = y - top;

                fLeftStorage[index] =
                    std::min(fLeftStorage[index], x);

                fRightStorage[index] =
                    std::max(fRightStorage[index], x);

                x += slope;
            }
        }

        for (int y = top; y < bottom; ++y)
        {
            int index = y - top;

            float leftX = fLeftStorage[index];
            float rightX = fRightStorage[index];

            if (leftX > rightX)
            {
                continue;
            }

            int left = std::max(
                0,
                (int)std::ceil(leftX - 0.5f));

            int right = std::min(
                fDevice.width(),
                (int)std::ceil(rightX - 0.5f));

            if (left >= right)
            {
                continue;
            }

            int width = right - left;
            GPixel *dst = fDevice.getAddr(left, y);

            if (shaderContext != nullptr)
            {
                shaderContext->shadeRow(
                    left,
                    y,
                    width,
                    fShaderStorage.data());

                if (paint.blendMode() == GBlendMode::kSrc ||
                    (paint.blendMode() == GBlendMode::kSrcOver &&
                     shaderIsOpaque))
                {
                    for (int i = 0; i < width; ++i)
                    {
                        dst[i] = fShaderStorage[i];
                    }
                }
                else
                {
                    for (int i = 0; i < width; ++i)
                    {
                        dst[i] = blendPixel(
                            fShaderStorage[i],
                            dst[i],
                            paint.blendMode());
                    }
                }
            }
            else
            {
                if (paint.blendMode() == GBlendMode::kSrc ||
                    (paint.blendMode() == GBlendMode::kSrcOver &&
                     solidIsOpaque))
                {
                    for (int i = 0; i < width; ++i)
                    {
                        dst[i] = solidPixel;
                    }
                }
                else
                {
                    for (int i = 0; i < width; ++i)
                    {
                        dst[i] = blendPixel(
                            solidPixel,
                            dst[i],
                            paint.blendMode());
                    }
                }
            }
        }
    }

    void save() override
    {
        fCTMStack.push_back(fCTM);
    }

    void restore() override
    {
        if (!fCTMStack.empty())
        {
            fCTM = fCTMStack.back();
            fCTMStack.pop_back();
        }
    }

    void concat(const GMatrix &matrix) override
    {
        fCTM = GMatrix::Concat(fCTM, matrix);
    }

private:
    GBitmap fDevice;
    GMatrix fCTM;
    std::vector<GMatrix> fCTMStack;
    std::vector<GPoint> fPointStorage;
    std::vector<GPixel> fShaderStorage;
    std::vector<float> fLeftStorage;
    std::vector<float> fRightStorage;
};

std::unique_ptr<GCanvas> GCreateCanvas(const GBitmap &device)
{
    return std::unique_ptr<GCanvas>(
        new MyCanvas(device));
}