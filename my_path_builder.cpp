#include "include/GPathBuilder.h"

void GPathBuilder::addPolygon(const GPoint pts[], int count)
{
    if (count <= 0)
    {
        return;
    }

    this->moveTo(pts[0]);

    for (int i = 1; i < count; ++i)
    {
        this->lineTo(pts[i]);
    }
}

void GPathBuilder::addRect(const GRect &rect, GPathDirection dir)
{
    if (dir == GPathDirection::kCW)
    {
        this->moveTo(rect.left, rect.top);
        this->lineTo(rect.right, rect.top);
        this->lineTo(rect.right, rect.bottom);
        this->lineTo(rect.left, rect.bottom);
    }
    else
    {
        this->moveTo(rect.left, rect.top);
        this->lineTo(rect.left, rect.bottom);
        this->lineTo(rect.right, rect.bottom);
        this->lineTo(rect.right, rect.top);
    }
}

void GPathBuilder::addOval(const GRect &r, GPathDirection dir)
{
    float cx = r.cx();
    float cy = r.cy();
    float rx = r.width() * 0.5f;
    float ry = r.height() * 0.5f;

    float c = 0.552284749831f;

    if (dir == GPathDirection::kCW)
    {
        this->moveTo(cx + rx, cy);
        this->cubicTo(cx + rx, cy + ry * c, cx + rx * c, cy + ry, cx, cy + ry);
        this->cubicTo(cx - rx * c, cy + ry, cx - rx, cy + ry * c, cx - rx, cy);
        this->cubicTo(cx - rx, cy - ry * c, cx - rx * c, cy - ry, cx, cy - ry);
        this->cubicTo(cx + rx * c, cy - ry, cx + rx, cy - ry * c, cx + rx, cy);
    }
    else
    {
        this->moveTo(cx + rx, cy);
        this->cubicTo(cx + rx, cy - ry * c, cx + rx * c, cy - ry, cx, cy - ry);
        this->cubicTo(cx - rx * c, cy - ry, cx - rx, cy - ry * c, cx - rx, cy);
        this->cubicTo(cx - rx, cy + ry * c, cx - rx * c, cy + ry, cx, cy + ry);
        this->cubicTo(cx + rx * c, cy + ry, cx + rx, cy + ry * c, cx + rx, cy);
    }
}
