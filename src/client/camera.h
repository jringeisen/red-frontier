#pragma once
#include "client/ground.h"

namespace rf {
// Angled view from above. Everything eases towards a target, so motion feels smooth.
class Camera {
public:
    static constexpr float kMinDist = 16, kMaxDist = 340;
    void lookAt(glm::vec2 focus, float distance, float yaw);
    void jumpTo(glm::vec2 focus);                       // ease to a place
    void pan(glm::vec2 screenDir, float dt);            // x right, y up; speed grows with distance
    void rotate(float radians) { yawT_ += radians; }
    // Positive steps zoom in, keeping the ground under the cursor in place.
    void zoom(float steps, glm::vec2 cursorPx, const Ground& g);
    void update(float dt, const Ground& g, glm::vec2 viewportPx);

    void film(glm::vec3 eye, glm::vec3 target, const Ground& g, glm::vec2 viewportPx); // placed by hand, for as long as this is called instead of update

    void film(glm::vec3 eye, glm::vec3 target, glm::vec2 viewportPx); // somewhere else than on Mars

    glm::vec3 ray(glm::vec2 px) const;
    bool pickGround(glm::vec2 px, const Ground& g, glm::vec3& hit) const { return g.raycast(eye, ray(px), hit); }
    bool project(glm::vec3 world, glm::vec2& px) const; // false when behind the camera
    float pixelsPerMetre(glm::vec3 world) const;
    bool visible(glm::vec3 centre, float radius) const;

    glm::vec3 eye{}, target{};
    glm::mat4 view{1}, proj{1}, viewProj{1};
    glm::vec2 viewport{1280, 720};
    glm::vec2 focus{512, 512};
    float dist = 90, yaw = 0;
    glm::vec3 shake{0};                                 // moves the eye and what it looks at; for the next update
    static constexpr float kFov = 0.72f;                // vertical, radians
private:
    void rebuild(const Ground& g);
    void look();
    glm::vec2 focusT_{512, 512};
    float distT_ = 90, yawT_ = 0, groundY_ = 0;
    bool first_ = true;
    glm::vec4 planes_[5];
};
} // namespace rf
