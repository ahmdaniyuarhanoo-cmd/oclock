// sky.cpp
#include "sky.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

namespace {

const char* SKY_VS = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 uViewProj;
out vec3 vDir;
void main() {
    vDir = aPos;
    vec4 clip = uViewProj * vec4(aPos, 1.0);
    gl_Position = clip.xyww;
}
)";

const char* SKY_FS = R"(
#version 330 core
in vec3 vDir;
out vec4 FragColor;

uniform vec3 uSunDir;
uniform vec3 uHorizonColor;
uniform vec3 uZenithColor;

void main() {
    vec3 dir = normalize(vDir);
    float h = clamp(dir.y, 0.0, 1.0);

    float steppedH = floor(h * 16.0) / 16.0;
    vec3 skyCol = mix(uHorizonColor, uZenithColor, pow(steppedH, 0.65));

    float sunDot = max(dot(dir, normalize(uSunDir)), 0.0);
    float sunDisc = smoothstep(0.9965, 0.9985, sunDot);
    float sunHalo = pow(sunDot, 28.0) * 0.45;
    skyCol += vec3(1.0, 0.88, 0.55) * (sunDisc * 1.4 + sunHalo);

    FragColor = vec4(skyCol, 1.0);
}
)";

} // namespace

bool Sky::init(const World& world) {
    if (!shader_.compile(SKY_VS, SKY_FS)) {
        return false;
    }
    domeMesh_.init();
    world.buildSkyDomeMesh(domeMesh_);
    return true;
}

void Sky::render(const glm::mat4& proj, const glm::mat4& view, float nowTime) {
    float sunAngle = nowTime * 0.08f + 0.6f;
    glm::vec3 sunDir = glm::normalize(glm::vec3(
        std::cos(sunAngle) * 0.7f,
        0.55f + 0.35f * std::sin(sunAngle),
        std::sin(sunAngle) * 0.7f
    ));

    glDepthFunc(GL_LEQUAL);
    shader_.use();
    glm::mat4 skyVP = proj * glm::mat4(glm::mat3(view));
    shader_.setMat4("uViewProj", glm::value_ptr(skyVP));
    shader_.setVec3("uSunDir", sunDir.x, sunDir.y, sunDir.z);
    shader_.setVec3("uHorizonColor", HORIZON_COLOR.r, HORIZON_COLOR.g, HORIZON_COLOR.b);
    shader_.setVec3("uZenithColor", ZENITH_COLOR.r, ZENITH_COLOR.g, ZENITH_COLOR.b);
    domeMesh_.draw();
    glDepthFunc(GL_LESS);
}