#include "include/GCanvas.h"
#include "include/GPaint.h"
#include "include/GRect.h"
#include "include/GColor.h"
#include "include/GPoint.h"

#include <string>
#include <cmath>
#include <algorithm>

static void drawStar(GCanvas *canvas, float cx, float cy, float outerR, const GPaint &paint)
{
    GPoint pts[10];

    float innerR = outerR * 0.4f;
    const float pi = 3.14159265f;

    for (int i = 0; i < 10; ++i)
    {
        float angle = -pi / 2 + i * pi / 5.0f;
        float r = (i % 2 == 0) ? outerR : innerR;

        pts[i] = {
            cx + std::cos(angle) * r,
            cy + std::sin(angle) * r};
    }

    canvas->drawConvexPolygon(pts, 10, paint);
}

std::string GDrawSomething(GCanvas *canvas, GISize dim)
{
    float width = dim.width;
    float height = dim.height;

    GColor white = {1, 1, 1, 1};
    GColor red = {1, 0, 0, 1};
    GColor blue = {0, 0, 1, 1};

    canvas->clear(white);

    float stripeHeight = height / 13.0f;
    for (int i = 0; i < 13; i += 2)
    {
        GRect stripeRect = {0, i * stripeHeight, width, (i + 1) * stripeHeight};
        canvas->drawRect(stripeRect, GPaint(red));
    }

    float blueWidth = width * 0.4f;
    float blueHeight = stripeHeight * 7.0f;
    GRect blueRect = {0, 0, blueWidth, blueHeight};
    canvas->drawRect(blueRect, GPaint(blue));

    int rows = 5;
    int cols = 6;
    float starRadius = std::min(blueWidth / 16.0f, blueHeight / 12.0f);

    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < cols; ++c)
        {
            float cx = blueWidth * (c + 1) / (cols + 1);
            float cy = blueHeight * (r + 1) / (rows + 1);

            drawStar(canvas, cx, cy, starRadius, GPaint(white));
        }
    }
    return "usa";
}