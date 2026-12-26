#include "client/camera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace rf {
static glm::vec2 clampMap(glm::vec2 p) { return glm::clamp(p, glm::vec2(12), glm::vec2(Ground::kQuads - 12)); }

void Camera::lookAt(glm::vec2 f, float d, float y) {
    focus = focusT_ = clampMap(f); dist = distT_ = std::clamp(d, kMinDist, kMaxDist); yaw = yawT_ = y; first_ = true;
}
void Camera::jumpTo(glm::vec2 f) { focusT_ = clampMap(f); }
void Camera::pan(glm::vec2 d, float dt) {
    const float len = glm::length(d);
    if (len < 1e-4f) return;
    d *= (len > 1 ? 1 / len : 1) * dt * (12 + distT_ * 0.85f);
    const glm::vec2 fwd(std::sin(yaw), -std::cos(yaw)), right(std::cos(yaw), std::sin(yaw));
    focusT_ = clampMap(focusT_ + right * d.x + fwd * d.y);
}
void Camera::zoom(float steps, glm::vec2 px, const Ground& g) {
    const float old = distT_;
    distT_ = std::clamp(distT_ * std::pow(0.86f, steps), kMinDist, kMaxDist);
    glm::vec3 hit;
    if (pickGround(px, g, hit)) {
        const glm::vec2 h(hit.x, hit.z);
        if (glm::length(h - focusT_) < old * 3) focusT_ = clampMap(focusT_ + (h - focusT_) * (1 - distT_ / old));
    }
}
void Camera::update(float dt, const Ground& g, glm::vec2 vp) {
    viewport = glm::max(vp, glm::vec2(1));
    const float k = 1 - std::exp(-dt * 13);
    focus += (focusT_ - focus) * k; dist += (distT_ - dist) * k; yaw += (yawT_ - yaw) * k;
    const float gy = g.height(focus.x, focus.y);
    groundY_ = first_ ? gy : groundY_ + (gy - groundY_) * (1 - std::exp(-dt * 6));
    first_ = false;
    rebuild(g);
}
void Camera::rebuild(const Ground& g) {
    // Low and cinematic up close, steeper for overview.
    const float t = std::clamp(std::log(dist / kMinDist) / std::log(kMaxDist / kMinDist), 0.f, 1.f);
    const float pitch = glm::mix(0.46f, 1.02f, t);
    target = glm::vec3(focus.x, groundY_ + 1.5f, focus.y) + shake;
    const glm::vec3 back(-std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
    eye = target + back * dist;
    if (eye.x > 0 && eye.z > 0 && eye.x < Ground::kQuads && eye.z < Ground::kQuads) eye.y = std::max(eye.y, g.height(eye.x, eye.z) + 4);
    look();
}
void Camera::film(glm::vec3 e, glm::vec3 t, const Ground& g, glm::vec2 vp) {
    viewport = glm::max(vp, glm::vec2(1));
    eye = e; target = t;
    focus = clampMap({t.x, t.z}); dist = std::max(1.f, glm::length(e - t)); first_ = true;
    if (eye.x > 0 && eye.z > 0 && eye.x < Ground::kQuads && eye.z < Ground::kQuads) eye.y = std::max(eye.y, g.height(eye.x, eye.z) + 4);
    look();
}
void Camera::film(glm::vec3 e, glm::vec3 t, glm::vec2 vp) {
    viewport = glm::max(vp, glm::vec2(1));
    eye = e; target = t;
    focus = {t.x, t.z}; dist = std::max(1.f, glm::length(e - t)); first_ = true;
    look();
}
void Camera::look() {
    view = glm::lookAt(eye, target, glm::vec3(0, 1, 0));
    // Near and far swapped: reversed depth keeps precision in the distance.
    proj = glm::perspectiveRH_ZO(kFov, viewport.x / viewport.y, 7000.f, 0.5f);
    viewProj = proj * view;
    const glm::mat4 m = glm::transpose(viewProj);
    planes_[0] = m[3] + m[0]; planes_[1] = m[3] - m[0]; planes_[2] = m[3] + m[1]; planes_[3] = m[3] - m[1]; planes_[4] = m[3] - m[2];
    for (auto& p : planes_) p /= glm::length(glm::vec3(p));
}
glm::vec3 Camera::ray(glm::vec2 px) const {
    const glm::vec4 f = glm::inverse(viewProj) * glm::vec4(px.x / viewport.x * 2 - 1, 1 - px.y / viewport.y * 2, 0.5f, 1);
    return glm::normalize(glm::vec3(f) / f.w - eye);
}
bool Camera::project(glm::vec3 w, glm::vec2& px) const {
    const glm::vec4 c = viewProj * glm::vec4(w, 1);
    if (c.w <= 0.01f) return false;
    px = {(c.x / c.w * 0.5f + 0.5f) * viewport.x, (0.5f - c.y / c.w * 0.5f) * viewport.y};
    return true;
}
float Camera::pixelsPerMetre(glm::vec3 w) const {
    return viewport.y / (2 * std::tan(kFov / 2) * std::max(0.5f, glm::dot(w - eye, glm::normalize(target - eye))));
}
bool Camera::visible(glm::vec3 c, float r) const {
    for (const auto& p : planes_) if (glm::dot(glm::vec3(p), c) + p.w < -r) return false;
    return true;
}
} // namespace rf
