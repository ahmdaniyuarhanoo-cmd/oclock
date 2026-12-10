// main.cpp
#define GLM_ENABLE_EXPERIMENTAL
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
#include "hud_buttons.hpp"
#endif
#include "inventory.hpp"
#include "pause_menu.hpp"
#include "renderer_utils.hpp"
#include "shader.hpp"
#include "sky.hpp"
#include "world.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {

const char* VOXEL_VS = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aAO;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out float vAO;
out float vViewDist;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vec4 viewPos = uView * worldPos;
    vWorldPos = worldPos.xyz;
    vNormal = normalize(mat3(uModel) * aNormal);
    vUV = aUV;
    vAO = aAO;
    vViewDist = length(viewPos.xyz);
    gl_Position = uProj * viewPos;
}
)";

const char* VOXEL_FS = R"(
#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vAO;
in float vViewDist;

out vec4 FragColor;

uniform sampler2D uAtlas;
uniform vec3 uSunDir;
uniform vec3 uHorizonColor;
uniform float uFogDensity;

void main() {
    vec3 texCol = texture(uAtlas, vUV).rgb;
    vec3 n = normalize(vNormal);
    vec3 sunDir = normalize(uSunDir);

    float ndotl = max(dot(n, sunDir), 0.0);
    float ambient = 0.34;
    float light = (ambient + ndotl * 0.72) * vAO;
    vec3 litCol = texCol * light;

    float fogFactor = 1.0 - exp(-pow(vViewDist * uFogDensity, 2.0));
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    vec3 finalCol = mix(litCol, uHorizonColor, fogFactor);

    FragColor = vec4(finalCol, 1.0);
}
)";

const char* UI_VS = R"(
#version 330 core
layout (location = 0) in vec2 aLocalPos;
layout (location = 1) in vec2 aLocalUV;

uniform vec2 uScreenSize;
uniform vec4 uPosSize;
uniform vec4 uUVRect;

out vec2 vUV;

void main() {
    vec2 px = uPosSize.xy + aLocalPos * uPosSize.zw;
    float ndcX = (px.x / uScreenSize.x) * 2.0 - 1.0;
    float ndcY = 1.0 - (px.y / uScreenSize.y) * 2.0;
    gl_Position = vec4(ndcX, ndcY, 0.0, 1.0);
    vUV = mix(uUVRect.xy, uUVRect.zw, aLocalUV);
}
)";

const char* UI_FS = R"(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uAtlas;
uniform vec4 uColor;
uniform int uUseTexture;

void main() {
    if (uUseTexture != 0) {
        vec4 tex = texture(uAtlas, vUV);
        FragColor = tex * uColor;
    } else {
        FragColor = uColor;
    }
}
)";

struct AppState {
    Inventory* inventory = nullptr;
    PauseMenu* pauseMenu = nullptr;
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    HudButtons* hudButtons = nullptr;
#endif
    World* world = nullptr;
    glm::vec3* playerPos = nullptr;
    glm::vec3* eyeOrigin = nullptr;
    glm::vec3* aimDir = nullptr;
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    bool* insideCube = nullptr;
#endif
    bool* terrainDirty = nullptr;
    bool* hasCursor = nullptr;
};

void syncCursorMode(GLFWwindow* window, const Inventory& inv, const PauseMenu& pause, bool& hasCursor) {
    bool uiActive = inv.isOpen() || pause.isOpen();
    glfwSetInputMode(window, GLFW_CURSOR, uiActive ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
    hasCursor = false;
}

void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (action != GLFW_PRESS) return;
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!st || !st->inventory || !st->pauseMenu || !st->hasCursor) return;

    if (key == GLFW_KEY_ESCAPE) {
        if (st->inventory->isOpen()) {
            st->inventory->setOpen(false);
            syncCursorMode(window, *st->inventory, *st->pauseMenu, *st->hasCursor);
            return;
        }
        st->pauseMenu->toggle();
        syncCursorMode(window, *st->inventory, *st->pauseMenu, *st->hasCursor);
    }
}

void scrollCallback(GLFWwindow* window, double /*xoffset*/, double yoffset) {
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!st || !st->inventory || st->inventory->isOpen() || (st->pauseMenu && st->pauseMenu->isOpen())) return;
    int delta = (yoffset > 0.0) ? 1 : ((yoffset < 0.0) ? -1 : 0);
    st->inventory->scrollHotbar(delta);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int /*mods*/) {
    auto* st = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!st || !st->inventory || !st->world) return;

    int w = 1080, h = 680;
    glfwGetFramebufferSize(window, &w, &h);
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(window, &mx, &my);

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && st->hudButtons) {
        HudButtons::ClickedButton clicked = st->hudButtons->handleClick(mx, my, w, h);
        if (clicked == HudButtons::ClickedButton::Pause && st->pauseMenu && st->hasCursor) {
            if (st->inventory->isOpen()) {
                st->inventory->setOpen(false);
            }
            st->pauseMenu->toggle();
            syncCursorMode(window, *st->inventory, *st->pauseMenu, *st->hasCursor);
            return;
        }
        if (clicked == HudButtons::ClickedButton::Perspective && st->insideCube) {
            *st->insideCube = !(*st->insideCube);
            return;
        }
    }
#endif

    if (st->pauseMenu && st->pauseMenu->isOpen()) {
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && st->hasCursor) {
            PauseMenu::Action act = st->pauseMenu->handleClick(mx, my, w, h);
            if (act == PauseMenu::Action::Resume) {
                st->pauseMenu->setOpen(false);
                syncCursorMode(window, *st->inventory, *st->pauseMenu, *st->hasCursor);
            } else if (act == PauseMenu::Action::Exit) {
                glfwSetWindowShouldClose(window, true);
            }
        }
        return;
    }

    if (st->inventory->isOpen()) {
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            st->inventory->handleMouseClick(mx, my, w, h, action == GLFW_PRESS);
        }
        return;
    }

    if (action != GLFW_PRESS) return;

    RaycastHit hit = st->world->raycast(*st->eyeOrigin, *st->aimDir, 7.5f);
    if (!hit.hit) return;

    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        BlockType brokenType = BlockType::Air;
        if (st->world->breakBlock(hit.blockCoord, brokenType)) {
            st->inventory->addItem(brokenType, 1);
            *st->terrainDirty = true;
        }
    } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        BlockType toPlace = st->inventory->activeBlockType();
        if (toPlace != BlockType::Air) {
            glm::ivec3 target = hit.blockCoord + hit.normal;
            constexpr float halfW = 0.42f;
            constexpr float playerH = 1.20f;
            AABB pBox{
                glm::vec3(st->playerPos->x - halfW, st->playerPos->y - playerH * 0.5f, st->playerPos->z - halfW),
                glm::vec3(st->playerPos->x + halfW, st->playerPos->y + playerH * 0.5f, st->playerPos->z + halfW)
            };
            if (st->world->placeBlock(target, toPlace, pBox)) {
                st->inventory->consumeActiveBlock();
                *st->terrainDirty = true;
            }
        }
    }
}

} // namespace

int main() {
    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1080, 680, "oclock", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW: " << glewGetErrorString(glewErr) << "\n";
        return -1;
    }

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glEnable(GL_DEPTH_TEST);

    ShaderProgram voxelShader, uiShader;
    if (!voxelShader.compile(VOXEL_VS, VOXEL_FS) || !uiShader.compile(UI_VS, UI_FS)) {
        return -1;
    }

    World world(2026u);
    world.initTextures();

    Sky sky;
    if (!sky.init(world)) return -1;

    Inventory inventory;
    inventory.initRender();

    PauseMenu pauseMenu;
    pauseMenu.init();

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    HudButtons hudButtons;
    hudButtons.init();
#endif

    BlockHighlightBox highlightBox;
    if (!highlightBox.init()) return -1;

    DynamicMesh terrainMesh, charMesh;
    terrainMesh.init();
    charMesh.init();
    world.buildCharacterMesh(charMesh, 1.2f);

    int startGy = world.terrainSurfaceY(0, 0);
    glm::vec3 playerPos(0.0f, (startGy + 0.5f) * CELL_SIZE + 0.65f, 0.0f);
    glm::vec3 playerVel(0.0f, 0.0f, 0.0f);
    glm::vec3 camForward(0.0f, 0.0f, -1.0f);
    float lookPitch = 0.05f;
    glm::vec3 camPos = playerPos;
    glm::vec3 eyeOrigin = playerPos;
    glm::vec3 aimDir = camForward;

    bool insideCube = true;
    bool f1WasPressed = false;
    bool eWasPressed = false;
    bool terrainDirty = true;
    glm::ivec3 lastChunkCenter(999999);

    double prevX = 0.0, prevY = 0.0;
    bool hasCursor = false;
    double lastFrameTime = glfwGetTime();

    AppState state{
        &inventory,
        &pauseMenu,
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
        &hudButtons,
#endif
        &world,
        &playerPos,
        &eyeOrigin,
        &aimDir,
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
        &insideCube,
#endif
        &terrainDirty,
        &hasCursor
    };
    glfwSetWindowUserPointer(window, &state);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);

    while (!glfwWindowShouldClose(window)) {
        double nowTime = glfwGetTime();
        float dt = static_cast<float>(nowTime - lastFrameTime);
        lastFrameTime = nowTime;
        dt = std::clamp(dt, 0.0f, 0.05f);

        bool uiLocked = inventory.isOpen() || pauseMenu.isOpen();

        bool eDown = glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS;
        if (eDown && !eWasPressed && !pauseMenu.isOpen()) {
            inventory.toggleOpen();
            syncCursorMode(window, inventory, pauseMenu, hasCursor);
        }
        eWasPressed = eDown;

        if (!uiLocked) {
            for (int k = 0; k < Inventory::HOTBAR_SIZE; ++k) {
                if (glfwGetKey(window, GLFW_KEY_1 + k) == GLFW_PRESS) {
                    inventory.setSelectedHotbarIndex(k);
                }
            }
        }

        bool f1Down = glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS;
        if (f1Down && !f1WasPressed && !uiLocked) insideCube = !insideCube;
        f1WasPressed = f1Down;

        double cx, cy;
        glfwGetCursorPos(window, &cx, &cy);
        if (!hasCursor) { prevX = cx; prevY = cy; hasCursor = true; }

        if (!uiLocked) {
            float dx = static_cast<float>(cx - prevX);
            float dy = static_cast<float>(cy - prevY);
            const float sens = 0.003f;
            camForward = glm::normalize(glm::rotate(camForward, -dx * sens, glm::vec3(0, 1, 0)));
            lookPitch = glm::clamp(lookPitch + dy * sens, -1.56f, 1.56f);
        }
        prevX = cx;
        prevY = cy;

        glm::vec3 right = glm::normalize(glm::cross(camForward, glm::vec3(0, 1, 0)));
        glm::vec3 wishDir(0.0f);
        if (!uiLocked) {
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wishDir += camForward;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wishDir -= camForward;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wishDir += right;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wishDir -= right;
            if (glm::length(wishDir) > 1e-4f) wishDir = glm::normalize(wishDir);
        }

        constexpr float moveSpeed = 9.0f;
        constexpr float jumpSpeed = 9.5f;
        constexpr float gravity = 26.0f;
        constexpr float halfW = 0.42f;
        constexpr float playerHalfH = 0.60f;

        playerVel.x = wishDir.x * moveSpeed;
        playerVel.z = wishDir.z * moveSpeed;

        float maxSupportTop = world.maxSupportTopUnderPlayer(playerPos, halfW);
        bool onGround = ((playerPos.y - playerHalfH) <= maxSupportTop + 0.06f) && (playerVel.y <= 0.08f);
        if (!uiLocked && glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS && onGround) {
            playerVel.y = jumpSpeed;
        }

        playerVel.y -= gravity * dt;
        world.moveAndCollidePlayer(playerPos, playerVel, dt);

        glm::ivec3 curCell(
            static_cast<int>(std::floor(playerPos.x / CELL_SIZE)),
            0,
            static_cast<int>(std::floor(playerPos.z / CELL_SIZE))
        );
        if (terrainDirty || curCell.x != lastChunkCenter.x || curCell.z != lastChunkCenter.z) {
            world.rebuildTerrainAround(terrainMesh, playerPos);
            lastChunkCenter = curCell;
            terrainDirty = false;
        }

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (h == 0) h = 1;
        glViewport(0, 0, w, h);
        glClearColor(HORIZON_COLOR.r, HORIZON_COLOR.g, HORIZON_COLOR.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 proj = glm::perspective(glm::radians(60.0f), static_cast<float>(w) / h, 0.1f, VIEW_DISTANCE * 4.0f);
        aimDir = glm::normalize(camForward * std::cos(lookPitch) - glm::vec3(0, 1, 0) * std::sin(lookPitch));
        eyeOrigin = playerPos + glm::vec3(0.0f, 0.35f, 0.0f);

        glm::vec3 camTarget;
        if (insideCube) {
            camPos = eyeOrigin;
            camTarget = camPos + aimDir * 5.0f;
        } else {
            glm::vec3 pivot = playerPos + glm::vec3(0.0f, 0.9f, 0.0f);
            float desiredDist = 7.5f;
            float safeDist = desiredDist;

            const int steps = 24;
            for (int i = 1; i <= steps; ++i) {
                float d = (static_cast<float>(i) / steps) * desiredDist;
                glm::vec3 samplePos = pivot - aimDir * d;
                int sgx = static_cast<int>(std::floor(samplePos.x / CELL_SIZE));
                int sgz = static_cast<int>(std::floor(samplePos.z / CELL_SIZE));
                float groundSurfaceY = (world.terrainSurfaceY(sgx, sgz) + 0.5f) * CELL_SIZE;
                if (samplePos.y <= groundSurfaceY + 0.35f) {
                    safeDist = std::max(0.8f, d - (desiredDist / steps));
                    break;
                }
            }

            camPos = pivot - aimDir * safeDist;
            int cgx = static_cast<int>(std::floor(camPos.x / CELL_SIZE));
            int cgz = static_cast<int>(std::floor(camPos.z / CELL_SIZE));
            float minCamY = (world.terrainSurfaceY(cgx, cgz) + 0.5f) * CELL_SIZE + 0.35f;
            if (camPos.y < minCamY) camPos.y = minCamY;
            camTarget = playerPos + aimDir * 2.0f;
        }

        glm::mat4 view = glm::lookAt(camPos, camTarget, glm::vec3(0, 1, 0));

        float sunAngle = static_cast<float>(nowTime) * 0.08f + 0.6f;
        glm::vec3 sunDir = glm::normalize(glm::vec3(
            std::cos(sunAngle) * 0.7f,
            0.55f + 0.35f * std::sin(sunAngle),
            std::sin(sunAngle) * 0.7f
        ));

        sky.render(proj, view, static_cast<float>(nowTime));

        voxelShader.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, world.atlasTexture());
        voxelShader.setInt("uAtlas", 0);
        voxelShader.setVec3("uSunDir", sunDir.x, sunDir.y, sunDir.z);
        voxelShader.setVec3("uHorizonColor", HORIZON_COLOR.r, HORIZON_COLOR.g, HORIZON_COLOR.b);
        voxelShader.setFloat("uFogDensity", 0.045f);
        voxelShader.setMat4("uView", glm::value_ptr(view));
        voxelShader.setMat4("uProj", glm::value_ptr(proj));

        glm::mat4 identity(1.0f);
        voxelShader.setMat4("uModel", glm::value_ptr(identity));
        terrainMesh.draw();

        if (!insideCube) {
            glm::mat4 charModel = glm::translate(glm::mat4(1.0f), playerPos);
            float charYaw = std::atan2(camForward.x, camForward.z);
            charModel = glm::rotate(charModel, charYaw, glm::vec3(0.0f, 1.0f, 0.0f));
            voxelShader.setMat4("uModel", glm::value_ptr(charModel));
            charMesh.draw();
        }

        if (!uiLocked) {
            RaycastHit hit = world.raycast(eyeOrigin, aimDir, 7.5f);
            if (hit.hit) {
                highlightBox.draw(proj * view, hit.blockCoord);
            }
        }

        inventory.render(uiShader, world.atlasTexture(), w, h, cx, cy, insideCube);
        #if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
        hudButtons.render(uiShader, w, h, cx, cy, insideCube);
#endif 
        pauseMenu.render(uiShader, w, h, cx, cy);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}