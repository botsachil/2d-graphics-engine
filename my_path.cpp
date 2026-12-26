#include "include/GPath.h"
#include <algorithm>
#include <cmath>

GRect GPath::bounds() const {
    if (fPts.empty()) {
        return {0, 0, 0, 0};
    }

    float left = fPts[0].x;
    float right = fPts[0].x;
    float top = fPts[0].y;
    float bottom = fPts[0].y;

    auto addPoint = [&](GPoint p) {
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        top = std::min(top, p.y);
        bottom = std::max(bottom, p.y);
    };

    auto quadValue = [](float a, float b, float c, float t) {
        float u = 1 - t;
        return u*u*a + 2*u*t*b + t*t*c;
    };

    auto cubicValue = [](float a, float b, float c,
                         float d, float t) {
        float u = 1 - t;
        return u*u*u*a + 3*u*u*t*b
             + 3*u*t*t*c + t*t*t*d;
    };

    GPath::Iter iter(*this);
    GPoint pts[GPath::kMaxNextPoints];

    while (auto verb = iter.next(pts)) {
        if (*verb == kMove) {
            addPoint(pts[0]);
        }
        else if (*verb == kLine) {
            addPoint(pts[0]);
            addPoint(pts[1]);
        }
        else if (*verb == kQuad) {
            addPoint(pts[0]);
            addPoint(pts[2]);

            for (int axis = 0; axis < 2; ++axis) {
                float a = axis == 0 ? pts[0].x : pts[0].y;
                float b = axis == 0 ? pts[1].x : pts[1].y;
                float c = axis == 0 ? pts[2].x : pts[2].y;

                float denom = a - 2*b + c;

                if (std::fabs(denom) > 1e-8f) {
                    float t = (a - b) / denom;

                    if (t > 0 && t < 1) {
                        float value = quadValue(a, b, c, t);

                        if (axis == 0) {
                            left = std::min(left, value);
                            right = std::max(right, value);
                        } else {
                            top = std::min(top, value);
                            bottom = std::max(bottom, value);
                        }
                    }
                }
            }
        }
        else if (*verb == kCubic) {
            addPoint(pts[0]);
            addPoint(pts[3]);

            for (int axis = 0; axis < 2; ++axis) {
                float p0 = axis == 0 ? pts[0].x : pts[0].y;
                float p1 = axis == 0 ? pts[1].x : pts[1].y;
                float p2 = axis == 0 ? pts[2].x : pts[2].y;
                float p3 = axis == 0 ? pts[3].x : pts[3].y;

                float a = -p0 + 3*p1 - 3*p2 + p3;
                float b = 2*(p0 - 2*p1 + p2);
                float c = p1 - p0;

                auto checkT = [&](float t) {
                    if (t > 0 && t < 1) {
                        float value = cubicValue(
                            p0, p1, p2, p3, t);

                        if (axis == 0) {
                            left = std::min(left, value);
                            right = std::max(right, value);
                        } else {
                            top = std::min(top, value);
                            bottom = std::max(bottom, value);
                        }
                    }
                };

                if (std::fabs(a) < 1e-8f) {
                    if (std::fabs(b) > 1e-8f) {
                        checkT(-c / b);
                    }
                } else {
                    float discriminant = b*b - 4*a*c;

                    if (discriminant >= 0) {
                        float root = std::sqrt(discriminant);
                        checkT((-b + root) / (2*a));
                        checkT((-b - root) / (2*a));
                    }
                }
            }
        }
    }

    return {left, top, right, bottom};
}