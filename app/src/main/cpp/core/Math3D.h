#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <limits>

namespace blendcraft {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

struct Vec2 {
    float x = 0.0f, y = 0.0f;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec3 normalized() const {
        float l = length();
        return l > 1e-6f ? (*this) * (1.0f / l) : Vec3(0, 1, 0);
    }
};

struct Vec4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
};

struct Quat {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
    Quat() = default;
    Quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}

    Quat normalized() const {
        float l = std::sqrt(x * x + y * y + z * z + w * w);
        return l > 1e-6f ? Quat(x / l, y / l, z / l, w / l) : Quat(0, 0, 0, 1);
    }

    Quat operator*(const Quat& r) const {
        return {
            w * r.x + x * r.w + y * r.z - z * r.y,
            w * r.y - x * r.z + y * r.w + z * r.x,
            w * r.z + x * r.y - y * r.x + z * r.w,
            w * r.w - x * r.x - y * r.y - z * r.z
        };
    }

    static Quat fromEulerXYZ(float rx, float ry, float rz) {
        float cx = std::cos(rx * 0.5f), sx = std::sin(rx * 0.5f);
        float cy = std::cos(ry * 0.5f), sy = std::sin(ry * 0.5f);
        float cz = std::cos(rz * 0.5f), sz = std::sin(rz * 0.5f);
        return Quat(
            sx * cy * cz - cx * sy * sz,
            cx * sy * cz + sx * cy * sz,
            cx * cy * sz - sx * sy * cz,
            cx * cy * cz + sx * sy * sz
        ).normalized();
    }

    static Quat slerp(const Quat& a, const Quat& b, float t) {
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        Quat b2 = b;
        if (dot < 0.0f) {
            dot = -dot;
            b2 = {-b.x, -b.y, -b.z, -b.w};
        }
        if (dot > 0.9995f) {
            return Quat(
                a.x + t * (b2.x - a.x),
                a.y + t * (b2.y - a.y),
                a.z + t * (b2.z - a.z),
                a.w + t * (b2.w - a.w)
            ).normalized();
        }
        float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
        float theta = theta0 * t;
        float sinTheta = std::sin(theta);
        float sinTheta0 = std::sin(theta0);
        float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
        float s1 = sinTheta / sinTheta0;
        return Quat(
            s0 * a.x + s1 * b2.x,
            s0 * a.y + s1 * b2.y,
            s0 * a.z + s1 * b2.z,
            s0 * a.w + s1 * b2.w
        ).normalized();
    }
};

// Column-major 4x4 matrix (OpenGL / Vulkan convention)
struct Mat4 {
    float m[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    static Mat4 identity() { return Mat4(); }

    float& at(int col, int row) { return m[col * 4 + row]; }
    float at(int col, int row) const { return m[col * 4 + row]; }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c) {
            for (int row = 0; row < 4; ++row) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    sum += at(k, row) * b.at(c, k);
                }
                r.at(c, row) = sum;
            }
        }
        return r;
    }

    Vec3 transformPoint(const Vec3& p) const {
        float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
        float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
        float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
        float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
        if (std::fabs(w) > 1e-6f && std::fabs(w - 1.0f) > 1e-5f) {
            return {x / w, y / w, z / w};
        }
        return {x, y, z};
    }

    Vec3 transformDir(const Vec3& d) const {
        return {
            m[0] * d.x + m[4] * d.y + m[8] * d.z,
            m[1] * d.x + m[5] * d.y + m[9] * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z
        };
    }

    static Mat4 translation(const Vec3& t) {
        Mat4 r;
        r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) {
        Mat4 r;
        r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
        return r;
    }

    static Mat4 fromQuat(const Quat& qIn) {
        Quat q = qIn.normalized();
        float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        Mat4 r;
        r.m[0] = 1 - 2 * (yy + zz); r.m[4] = 2 * (xy - wz);     r.m[8]  = 2 * (xz + wy);
        r.m[1] = 2 * (xy + wz);     r.m[5] = 1 - 2 * (xx + zz); r.m[9]  = 2 * (yz - wx);
        r.m[2] = 2 * (xz - wy);     r.m[6] = 2 * (yz + wx);     r.m[10] = 1 - 2 * (xx + yy);
        return r;
    }

    static Mat4 composeTRS(const Vec3& t, const Quat& q, const Vec3& s) {
        Mat4 rot = fromQuat(q);
        Mat4 r;
        r.m[0] = rot.m[0] * s.x; r.m[1] = rot.m[1] * s.x; r.m[2]  = rot.m[2] * s.x;  r.m[3] = 0;
        r.m[4] = rot.m[4] * s.y; r.m[5] = rot.m[5] * s.y; r.m[6]  = rot.m[6] * s.y;  r.m[7] = 0;
        r.m[8] = rot.m[8] * s.z; r.m[9] = rot.m[9] * s.z; r.m[10] = rot.m[10] * s.z; r.m[11] = 0;
        r.m[12] = t.x;           r.m[13] = t.y;           r.m[14] = t.z;             r.m[15] = 1;
        return r;
    }

    static Mat4 perspective(float fovYRad, float aspect, float nearZ, float farZ) {
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        Mat4 r;
        std::fill(std::begin(r.m), std::end(r.m), 0.0f);
        r.m[0] = f / std::max(aspect, 0.01f);
        r.m[5] = f;
        r.m[10] = (farZ + nearZ) / (nearZ - farZ);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
        return r;
    }

    static Mat4 ortho(float left, float right, float bottom, float top, float nearZ, float farZ) {
        Mat4 r;
        std::fill(std::begin(r.m), std::end(r.m), 0.0f);
        r.m[0] = 2.0f / (right - left);
        r.m[5] = 2.0f / (top - bottom);
        r.m[10] = -2.0f / (farZ - nearZ);
        r.m[12] = -(right + left) / (right - left);
        r.m[13] = -(top + bottom) / (top - bottom);
        r.m[14] = -(farZ + nearZ) / (farZ - nearZ);
        r.m[15] = 1.0f;
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        Vec3 f = (target - eye).normalized();
        Vec3 s = f.cross(up).normalized();
        Vec3 u = s.cross(f);
        Mat4 r;
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -s.dot(eye);
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -u.dot(eye);
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = f.dot(eye);
        r.m[3] = 0;    r.m[7] = 0;    r.m[11] = 0;    r.m[15] = 1;
        return r;
    }

    Mat4 inverse() const {
        float inv[16];
        inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
        inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
        inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
        inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
        inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
        inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
        inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
        inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
        inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
        inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
        inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
        inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];

        float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
        if (std::fabs(det) < 1e-10f) return Mat4::identity();
        float invDet = 1.0f / det;
        Mat4 out;
        for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * invDet;
        return out;
    }

    // Convert Blender Z-up right-handed to OpenGL Y-up right-handed: (x, y, z)_B -> (x, z, -y)_GL
    static Mat4 blenderToOpenGL() {
        Mat4 r;
        r.m[0] = 1; r.m[4] = 0;  r.m[8]  = 0; r.m[12] = 0;
        r.m[1] = 0; r.m[5] = 0;  r.m[9]  = 1; r.m[13] = 0;
        r.m[2] = 0; r.m[6] = -1; r.m[10] = 0; r.m[14] = 0;
        r.m[3] = 0; r.m[7] = 0;  r.m[11] = 0; r.m[15] = 1;
        return r;
    }
};

struct AABB {
    Vec3 minPt{1e30f, 1e30f, 1e30f};
    Vec3 maxPt{-1e30f, -1e30f, -1e30f};

    void expand(const Vec3& p) {
        minPt.x = std::min(minPt.x, p.x);
        minPt.y = std::min(minPt.y, p.y);
        minPt.z = std::min(minPt.z, p.z);
        maxPt.x = std::max(maxPt.x, p.x);
        maxPt.y = std::max(maxPt.y, p.y);
        maxPt.z = std::max(maxPt.z, p.z);
    }

    bool valid() const { return minPt.x <= maxPt.x; }
    Vec3 center() const { return (minPt + maxPt) * 0.5f; }
    Vec3 extents() const { return (maxPt - minPt) * 0.5f; }
    float radius() const { return extents().length(); }

    AABB transformed(const Mat4& m) const {
        if (!valid()) return {};
        AABB out;
        for (int ix = 0; ix < 2; ++ix)
            for (int iy = 0; iy < 2; ++iy)
                for (int iz = 0; iz < 2; ++iz)
                    out.expand(m.transformPoint({
                        ix ? maxPt.x : minPt.x,
                        iy ? maxPt.y : minPt.y,
                        iz ? maxPt.z : minPt.z
                    }));
        return out;
    }
};

struct Ray {
    Vec3 origin;
    Vec3 dir; // normalized

    bool intersectAABB(const AABB& box, float& tOut) const {
        if (!box.valid()) return false;
        float tmin = -1e30f, tmax = 1e30f;
        const float o[3] = {origin.x, origin.y, origin.z};
        const float d[3] = {dir.x, dir.y, dir.z};
        const float bmin[3] = {box.minPt.x, box.minPt.y, box.minPt.z};
        const float bmax[3] = {box.maxPt.x, box.maxPt.y, box.maxPt.z};
        for (int i = 0; i < 3; ++i) {
            if (std::fabs(d[i]) < 1e-7f) {
                if (o[i] < bmin[i] || o[i] > bmax[i]) return false;
            } else {
                float t1 = (bmin[i] - o[i]) / d[i];
                float t2 = (bmax[i] - o[i]) / d[i];
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) return false;
            }
        }
        if (tmax < 0.0f) return false;
        tOut = tmin >= 0.0f ? tmin : tmax;
        return true;
    }
};

struct Frustum {
    Vec4 planes[6]; // left, right, bottom, top, near, far

    static Frustum fromViewProj(const Mat4& vp) {
        Frustum f;
        auto row = [&](int r) -> Vec4 {
            return {vp.at(0, r), vp.at(1, r), vp.at(2, r), vp.at(3, r)};
        };
        Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto add = [](Vec4 a, Vec4 b) -> Vec4 { return {a.x+b.x, a.y+b.y, a.z+b.z, a.w+b.w}; };
        auto sub = [](Vec4 a, Vec4 b) -> Vec4 { return {a.x-b.x, a.y-b.y, a.z-b.z, a.w-b.w}; };
        f.planes[0] = add(r3, r0);
        f.planes[1] = sub(r3, r0);
        f.planes[2] = add(r3, r1);
        f.planes[3] = sub(r3, r1);
        f.planes[4] = add(r3, r2);
        f.planes[5] = sub(r3, r2);
        for (int i = 0; i < 6; ++i) {
            float l = std::sqrt(f.planes[i].x*f.planes[i].x + f.planes[i].y*f.planes[i].y + f.planes[i].z*f.planes[i].z);
            if (l > 1e-6f) {
                f.planes[i].x /= l; f.planes[i].y /= l; f.planes[i].z /= l; f.planes[i].w /= l;
            }
        }
        return f;
    }

    bool intersectsSphere(const Vec3& c, float radius) const {
        for (int i = 0; i < 6; ++i) {
            float dist = planes[i].x * c.x + planes[i].y * c.y + planes[i].z * c.z + planes[i].w;
            if (dist < -radius) return false;
        }
        return true;
    }
};

} // namespace blendcraft
