// main.cpp
#define GLM_ENABLE_EXPERIMENTAL
#include <SDL.h>

#if defined(__ANDROID__) || defined(USE_GLES3)
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
#include "hud_buttons.hpp"
#endif
#include "inventory.hpp"
#include "main_menu.hpp"
#include "pause_menu.hpp"
#include "renderer_utils.hpp"
#include "shader.hpp"
#include "sky.hpp"
#include "world.hpp"
#include "world_save.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

std::string buildShaderSource(const char* sourceBody, bool isFragment) {
    std::string out;
#if defined(__ANDROID__) || defined(USE_GLES3)
    out += "#version 300 es\n";
    if (isFragment) {
        out += "precision mediump float;\n";
    }
#else
    out += "#version 330 core\n";
#endif
    out += sourceBody;
    return out;
}

const char* VOXEL_VS_BODY = R"(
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

const char* VOXEL_FS_BODY = R"(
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

const char* UI_VS_BODY = R"(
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

const char* UI_FS_BODY = R"(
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

struct LaunchParams {
    unsigned int seed = 2026u;
    std::string worldName = "default";
};

LaunchParams parseCliArgs(int argc, char** argv) {
    LaunchParams p;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--seed" && i + 1 < argc) {
            p.seed = static_cast<unsigned int>(std::strtoul(argv[++i], nullptr, 10));
        } else if (arg == "--world" && i + 1 < argc) {
            p.worldName = argv[++i];
        }
    }
    return p;
}

void syncCursorMode(GameState gameState, const Inventory& inv, const PauseMenu& pause, bool& hasCursor) {
#if !defined(__ANDROID__)
    bool uiActive = (gameState != GameState::Playing) || inv.isOpen() || pause.isOpen();
    SDL_SetRelativeMouseMode(uiActive ? SDL_FALSE : SDL_TRUE);
#else
    (void)gameState;
    (void)inv;
    (void)pause;
#endif
    hasCursor = false;
}

void applyBlockAction(
    bool isBreak,
    World& world,
    Inventory& inventory,
    const glm::vec3& playerPos,
    const glm::vec3& eyeOrigin,
    const glm::vec3& aimDir,
    bool& terrainDirty
) {
    RaycastHit hit = world.raycast(eyeOrigin, aimDir, 7.5f);
    if (!hit.hit) return;

    if (isBreak) {
        BlockType brokenType = BlockType::Air;
        if (world.breakBlock(hit.blockCoord, brokenType)) {
            inventory.addItem(brokenType, 1);
            terrainDirty = true;
        }
    } else {
        BlockType toPlace = inventory.activeBlockType();
        if (toPlace != BlockType::Air) {
            glm::ivec3 target = hit.blockCoord + hit.normal;
            constexpr float halfW = 0.42f;
            constexpr float playerH = 1.20f;
            AABB pBox{
                glm::vec3(playerPos.x - halfW, playerPos.y - playerH * 0.5f, playerPos.z - halfW),
                glm::vec3(playerPos.x + halfW, playerPos.y + playerH * 0.5f, playerPos.z + halfW)
            };
            if (world.placeBlock(target, toPlace, pBox)) {
                inventory.consumeActiveBlock();
                terrainDirty = true;
            }
        }
    }
}

void saveCurrentSession(
    GameState gameState,
    unsigned int activeSeed,
    const World& world,
    const Inventory& inventory,
    const glm::vec3& playerPos,
    const glm::vec3& camForward,
    float lookPitch
) {
    if (gameState != GameState::Playing) return;

    WorldSaveData data;
    data.seed = activeSeed;
    data.playerPos = playerPos;
    data.camForward = camForward;
    data.lookPitch = lookPitch;
    data.selectedHotbarIndex = inventory.selectedHotbarIndex();
    world.exportChanges(data.placed, data.broken);

    WorldSaveManager::saveWorld(activeSeed, data);
}

} // namespace

int main(int argc, char** argv) {
    const LaunchParams launch = parseCliArgs(argc, argv);

    // إجبار الاتجاه الأفقي قبل تهيئة الفيديو وإنشاء النافذة
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "Failed to initialize SDL2: " << SDL_GetError() << "\n";
        return -1;
    }

    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");

#if defined(__ANDROID__) || defined(USE_GLES3)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    Uint32 winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
#if defined(__ANDROID__)
    winFlags |= SDL_WINDOW_FULLSCREEN;
#endif

    const std::string winTitle = "oclock - " + launch.worldName;
    SDL_Window* window = SDL_CreateWindow(
        winTitle.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        720,
        winFlags
    );
    if (!window) {
        std::cerr << "Failed to create SDL window: " << SDL_GetError() << "\n";
        SDL_Quit();
        return -1;
    }

    SDL_GLContext glContext = SDL_GL_CreateContext(window);
    if (!glContext) {
        std::cerr << "Failed to create OpenGL context: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    SDL_GL_SetSwapInterval(1);

#if !defined(__ANDROID__) && !defined(USE_GLES3)
    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW: " << glewGetErrorString(glewErr) << "\n";
        SDL_GL_DeleteContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }
#endif

    glEnable(GL_DEPTH_TEST);

    const std::string voxelVsSrc = buildShaderSource(VOXEL_VS_BODY, false);
    const std::string voxelFsSrc = buildShaderSource(VOXEL_FS_BODY, true);
    const std::string uiVsSrc    = buildShaderSource(UI_VS_BODY, false);
    const std::string uiFsSrc    = buildShaderSource(UI_FS_BODY, true);

    ShaderProgram voxelShader, uiShader;
    if (!voxelShader.compile(voxelVsSrc.c_str(), voxelFsSrc.c_str()) ||
        !uiShader.compile(uiVsSrc.c_str(), uiFsSrc.c_str())) {
        SDL_GL_DeleteContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    unsigned int activeSeed = launch.seed;
    World world(activeSeed);
    world.initTextures();

    Sky sky;
    if (!sky.init(world)) {
        SDL_GL_DeleteContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    Inventory inventory;
    inventory.initRender();

    PauseMenu pauseMenu;
    pauseMenu.init();

    MainMenu mainMenu;
    mainMenu.init();

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    HudButtons hudButtons;
    hudButtons.init();
#endif

    // قراءة الأبعاد الحقيقية للنافذة وتمريرها فوراً إلى hudButtons وmainMenu بعد إنشاء السياق
    int initW = 1280, initH = 720;
    SDL_GL_GetDrawableSize(window, &initW, &initH);
    if (initH == 0) initH = 1;
    mainMenu.layout(initW, initH);
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
    hudButtons.layout(initW, initH);
#endif

    BlockHighlightBox highlightBox;
    if (!highlightBox.init()) {
        SDL_GL_DeleteContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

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
    bool terrainDirty = true;
    glm::ivec3 lastChunkCenter(999999);

    GameState gameState = GameState::MainMenu;
    double curX = static_cast<double>(initW) * 0.5;
    double curY = static_cast<double>(initH) * 0.5;
    bool hasCursor = false;
    bool running = true;

    syncCursorMode(gameState, inventory, pauseMenu, hasCursor);

    auto startWorldWithSeed = [&](unsigned int chosenSeed) {
        activeSeed = chosenSeed;
        world = World(activeSeed);
        world.initTextures();
        sky.init(world);
        world.buildCharacterMesh(charMesh, 1.2f);

        int gy = world.terrainSurfaceY(0, 0);
        playerPos = glm::vec3(0.0f, (gy + 0.5f) * CELL_SIZE + 0.65f, 0.0f);
        playerVel = glm::vec3(0.0f, 0.0f, 0.0f);
        camForward = glm::vec3(0.0f, 0.0f, -1.0f);
        lookPitch = 0.05f;

        WorldSaveData loadedData;
        if (WorldSaveManager::loadWorld(activeSeed, loadedData)) {
            world.importChanges(loadedData.placed, loadedData.broken);
            playerPos = loadedData.playerPos;
            if (glm::length(loadedData.camForward) > 1e-4f) {
                camForward = glm::normalize(loadedData.camForward);
            }
            lookPitch = glm::clamp(loadedData.lookPitch, -1.56f, 1.56f);
            inventory.setSelectedHotbarIndex(loadedData.selectedHotbarIndex);
        }

        lastChunkCenter = glm::ivec3(999999);
        terrainDirty = true;
        mainMenu.stopTextEditing();
        gameState = GameState::Playing;
        syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
    };

#if defined(__ANDROID__)
    bool touchCamActive = false;
    SDL_FingerID touchCamFinger = 0;
    float lastFingerNormX = 0.0f;
    float lastFingerNormY = 0.0f;
    bool menuTouchDown = false;
    SDL_FingerID menuTouchFinger = 0;
    float menuTouchDownNormX = 0.0f;
    float menuTouchDownNormY = 0.0f;
#endif

    Uint64 lastCounter = SDL_GetPerformanceCounter();
    const Uint64 startCounter = lastCounter;

    while (running) {
        const Uint64 nowCounter = SDL_GetPerformanceCounter();
        const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
        float dt = static_cast<float>(static_cast<double>(nowCounter - lastCounter) / freq);
        lastCounter = nowCounter;
        dt = std::clamp(dt, 0.0f, 0.05f);
        const float nowTime = static_cast<float>(static_cast<double>(nowCounter - startCounter) / freq);

        int winW = 1280, winH = 720;
        SDL_GL_GetDrawableSize(window, &winW, &winH);
        if (winH == 0) winH = 1;
        mainMenu.layout(winW, winH);
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
        hudButtons.layout(winW, winH);
#endif

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_APP_WILLENTERBACKGROUND:
                    saveCurrentSession(gameState, activeSeed, world, inventory, playerPos, camForward, lookPitch);
                    break;

                case SDL_QUIT:
                    saveCurrentSession(gameState, activeSeed, world, inventory, playerPos, camForward, lookPitch);
                    running = false;
                    break;

                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                        ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                        SDL_GL_GetDrawableSize(window, &winW, &winH);
                        if (winH == 0) winH = 1;
                        mainMenu.layout(winW, winH);
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
                        hudButtons.layout(winW, winH);
#endif
                    }
                    break;
                case SDL_TEXTINPUT:
                  if (gameState == GameState::MainMenu) {
                      mainMenu.handleTextInput(ev.text.text);
                  }
                  break;

                case SDL_KEYDOWN:
                    if (ev.key.repeat == 0) {
                        SDL_Scancode sc = ev.key.keysym.scancode;
                        if (gameState == GameState::MainMenu) {
                            if (sc == SDL_SCANCODE_BACKSPACE &&
                                (mainMenu.isEditingName() || mainMenu.isSocialOpen())) {
                                mainMenu.handleBackspace();
                                break;
                            }
                            if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER) {
                                if (mainMenu.isEditingName()) {
                                    mainMenu.stopTextEditing();
                                } else if (!mainMenu.isSocialOpen()) {
                                    startWorldWithSeed(mainMenu.selectedSeed());
                                }
                                break;
                            }
                            if (sc == SDL_SCANCODE_SPACE &&
                                !mainMenu.isEditingName() &&
                                !mainMenu.isSocialOpen()) {
                                startWorldWithSeed(mainMenu.selectedSeed());
                                break;
                            }
                            if (sc == SDL_SCANCODE_ESCAPE) {
                                if (mainMenu.isEditingName()) {
                                    mainMenu.stopTextEditing();
                                } else {
                                    running = false;
                                }
                            }
                            break;
                        }
    #if !defined(__ANDROID__)
                        if (sc == SDL_SCANCODE_ESCAPE) {
                            if (inventory.isOpen()) {
                                inventory.setOpen(false);
                                syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                            } else {
                                pauseMenu.toggle();
                                syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                            }
                        } else if (sc == SDL_SCANCODE_E && !pauseMenu.isOpen()) {
                            inventory.toggleOpen();
                            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                        } else if (sc == SDL_SCANCODE_F1 && !(inventory.isOpen() || pauseMenu.isOpen())) {
                            insideCube = !insideCube;
                        } else if (!(inventory.isOpen() || pauseMenu.isOpen())) {
                            for (int k = 0; k < Inventory::HOTBAR_SIZE; ++k) {
                                if (sc == static_cast<SDL_Scancode>(SDL_SCANCODE_1 + k)) {
                                    inventory.setSelectedHotbarIndex(k);
                                }
                            }
                        }
    #endif
                    }
                    break;

#if !defined(__ANDROID__)
                case SDL_MOUSEWHEEL:
                    if (gameState == GameState::Playing && !inventory.isOpen() && !pauseMenu.isOpen()) {
                        int delta = (ev.wheel.y > 0) ? 1 : ((ev.wheel.y < 0) ? -1 : 0);
                        inventory.scrollHotbar(delta);
                    }
                    break;

                case SDL_MOUSEMOTION:
                    curX = static_cast<double>(ev.motion.x);
                    curY = static_cast<double>(ev.motion.y);
                    if (!hasCursor) {
                        hasCursor = true;
                        break;
                    }
                    if (gameState == GameState::Playing && !inventory.isOpen() && !pauseMenu.isOpen()) {
                        const float sens = 0.003f;
                        float dx = static_cast<float>(ev.motion.xrel);
                        float dy = static_cast<float>(ev.motion.yrel);
                        camForward = glm::normalize(glm::rotate(camForward, -dx * sens, glm::vec3(0, 1, 0)));
                        lookPitch = glm::clamp(lookPitch + dy * sens, -1.56f, 1.56f);
                    }
                    break;

                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    curX = static_cast<double>(ev.button.x);
                    curY = static_cast<double>(ev.button.y);
                    bool pressed = (ev.type == SDL_MOUSEBUTTONDOWN);

                    if (gameState == GameState::MainMenu) {
                        if (ev.button.button == SDL_BUTTON_LEFT && pressed) {
                            MainMenu::Action act = mainMenu.handleClick(curX, curY, winW, winH);
                            if (act == MainMenu::Action::StartGame) {
                                startWorldWithSeed(mainMenu.selectedSeed());
                            } else if (act == MainMenu::Action::ExitGame) {
                                running = false;
                            }
                        }
                        break;
                    }

#if defined(ENABLE_TOUCH_UI)
                    if (ev.button.button == SDL_BUTTON_LEFT && pressed) {
                        HudButtons::ClickedButton clicked = hudButtons.handleClick(curX, curY, winW, winH);
                        if (clicked == HudButtons::ClickedButton::Pause) {
                            if (inventory.isOpen()) inventory.setOpen(false);
                            pauseMenu.toggle();
                            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                            break;
                        }
                        if (clicked == HudButtons::ClickedButton::Perspective) {
                            insideCube = !insideCube;
                            break;
                        }
                    }
#endif
                    if (pauseMenu.isOpen()) {
                        if (ev.button.button == SDL_BUTTON_LEFT && pressed) {
                            PauseMenu::Action act = pauseMenu.handleClick(curX, curY, winW, winH);
                            if (act == PauseMenu::Action::Resume) {
                                pauseMenu.setOpen(false);
                                syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                            } else if (act == PauseMenu::Action::Exit) {
                                saveCurrentSession(gameState, activeSeed, world, inventory, playerPos, camForward, lookPitch);
                                pauseMenu.setOpen(false);
                                inventory.setOpen(false);
                                gameState = GameState::MainMenu;
                                syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                            }
                        }
                        break;
                    }

                    if (inventory.isOpen()) {
                        if (ev.button.button == SDL_BUTTON_LEFT) {
                            inventory.handleMouseClick(curX, curY, winW, winH, pressed);
                        }
                        break;
                    }

                    if (pressed) {
                        if (ev.button.button == SDL_BUTTON_LEFT) {
                            applyBlockAction(true, world, inventory, playerPos, eyeOrigin, aimDir, terrainDirty);
                        } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                            applyBlockAction(false, world, inventory, playerPos, eyeOrigin, aimDir, terrainDirty);
                        }
                    }
                    break;
                }
#endif

// استبدل كتلة #if defined(__ANDROID__) داخل حلقة SDL_PollEvent في main.cpp بالتالي:
#if defined(__ANDROID__)
                case SDL_FINGERDOWN: {
                    const float px = ev.tfinger.x * static_cast<float>(winW);
                    const float py = ev.tfinger.y * static_cast<float>(winH);
                    curX = static_cast<double>(px);
                    curY = static_cast<double>(py);

                    if (gameState == GameState::MainMenu) {
                        mainMenu.onFingerDown(ev.tfinger.fingerId, ev.tfinger.x, ev.tfinger.y, winW, winH);
                        break;
                    }

                    if (pauseMenu.isOpen()) {
                        pauseMenu.handleClick(px, py, winW, winH);
                        break;
                    }

                    if (inventory.isOpen()) {
                        inventory.handleMouseClick(curX, curY, winW, winH, true);
                        break;
                    }

                    if (inventory.handleHotbarTouch(px, py, winW, winH)) {
                        break;
                    }

                    hudButtons.onFingerDown(
                        ev.tfinger.fingerId,
                        ev.tfinger.x,
                        ev.tfinger.y,
                        winW,
                        winH,
                        inventory.isOpen()
                    );
                    break;
                }

                case SDL_FINGERMOTION: {
                    if (gameState != GameState::Playing || pauseMenu.isOpen()) break;
                    curX = static_cast<double>(ev.tfinger.x * static_cast<float>(winW));
                    curY = static_cast<double>(ev.tfinger.y * static_cast<float>(winH));
                    if (inventory.isOpen()) {
                        inventory.handleMouseClick(curX, curY, winW, winH, true);
                        break;
                    }
                    hudButtons.onFingerMotion(
                        ev.tfinger.fingerId,
                        ev.tfinger.x,
                        ev.tfinger.y,
                        winW,
                        winH
                    );
                    break;
                }

                case SDL_FINGERUP: {
                    const float px = ev.tfinger.x * static_cast<float>(winW);
                    const float py = ev.tfinger.y * static_cast<float>(winH);
                    curX = static_cast<double>(px);
                    curY = static_cast<double>(py);

                    if (gameState == GameState::MainMenu) {
                        if (mainMenu.onFingerUp(ev.tfinger.fingerId, ev.tfinger.x, ev.tfinger.y, winW, winH)) {
                            if (!mainMenu.isLaunchSequenceActive()) {
                                running = false;
                            }
                        }
                        break;
                    }

                    if (pauseMenu.isOpen()) {
                        PauseMenu::Action act = pauseMenu.handleClick(px, py, winW, winH);
                        if (act == PauseMenu::Action::Resume) {
                            pauseMenu.setOpen(false);
                            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                        } else if (act == PauseMenu::Action::Exit) {
                            pauseMenu.setOpen(false);
                            inventory.setOpen(false);
                            gameState = GameState::MainMenu;
                            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
                        }
                        break;
                    }

                    if (inventory.isOpen()) {
                        inventory.handleMouseClick(curX, curY, winW, winH, false);
                    }

                    hudButtons.onFingerUp(
                        ev.tfinger.fingerId,
                        ev.tfinger.x,
                        ev.tfinger.y,
                        winW,
                        winH
                    );
                    break;
                }
#endif

                default:
                    break;
            }
        }

        glViewport(0, 0, winW, winH);
        glClearColor(HORIZON_COLOR.r, HORIZON_COLOR.g, HORIZON_COLOR.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

               if (gameState == GameState::MainMenu) {
        mainMenu.update(nowTime);
        if (mainMenu.consumeLaunchReady()) {
            startWorldWithSeed(mainMenu.selectedSeed());
            continue;
        }
        mainMenu.render(uiShader, winW, winH, curX, curY);
        SDL_GL_SwapWindow(window);
        continue;
    }


        bool uiLocked = inventory.isOpen() || pauseMenu.isOpen();
        glm::vec3 right = glm::normalize(glm::cross(camForward, glm::vec3(0, 1, 0)));
        glm::vec3 wishDir(0.0f);
        bool jumpRequested = false;

#if !defined(__ANDROID__)
        const Uint8* keyState = SDL_GetKeyboardState(nullptr);
        if (!uiLocked) {
            if (keyState[SDL_SCANCODE_W]) wishDir += camForward;
            if (keyState[SDL_SCANCODE_S]) wishDir -= camForward;
            if (keyState[SDL_SCANCODE_D]) wishDir += right;
            if (keyState[SDL_SCANCODE_A]) wishDir -= right;
            jumpRequested = keyState[SDL_SCANCODE_SPACE] != 0;
        }
#endif

#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
#if defined(__ANDROID__)
        hudButtons.update(nowTime, true);
#else
        hudButtons.update(nowTime, false);
#endif
        if (!uiLocked) {
            float lookDx = 0.0f, lookDy = 0.0f;
            if (hudButtons.consumeLookDelta(lookDx, lookDy)) {
                const float touchSens = 0.0042f;
                camForward = glm::normalize(glm::rotate(camForward, -lookDx * touchSens, glm::vec3(0, 1, 0)));
                lookPitch = glm::clamp(lookPitch + lookDy * touchSens, -1.56f, 1.56f);
            }

            float jx = hudButtons.moveX();
            float jy = hudButtons.moveY();
            if (std::abs(jx) > 0.01f || std::abs(jy) > 0.01f) {
                wishDir += camForward * (-jy) + right * jx;
            }

            if (hudButtons.consumeJumpPressed()) {
                jumpRequested = true;
            }
            if (hudButtons.consumeBreakPressed()) {
                applyBlockAction(true, world, inventory, playerPos, eyeOrigin, aimDir, terrainDirty);
            }
            if (hudButtons.consumePlacePressed()) {
                applyBlockAction(false, world, inventory, playerPos, eyeOrigin, aimDir, terrainDirty);
            }
        }
        if (hudButtons.consumeBagToggled() && !pauseMenu.isOpen()) {
            inventory.toggleOpen();
            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
        }
        if (hudButtons.consumeViewToggled() && !uiLocked) {
            insideCube = !insideCube;
        }
        if (hudButtons.consumePauseToggled()) {
            if (inventory.isOpen()) inventory.setOpen(false);
            pauseMenu.toggle();
            syncCursorMode(gameState, inventory, pauseMenu, hasCursor);
        }
#endif


        if (glm::length(wishDir) > 1e-4f) {
            wishDir = glm::normalize(wishDir);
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
        if (!uiLocked && jumpRequested && onGround) {
            playerVel.y = jumpSpeed;
        }

        playerVel.y -= gravity * dt;
        world.moveAndCollidePlayer(playerPos, playerVel, dt);

        glm::ivec3 curCell(
            static_cast<int>(std::floor(playerPos.x / CELL_SIZE)),
            0,
            static_cast<int>(std::floor(playerPos.z / CELL_SIZE))
        );
        if (terrainDirty ||
            std::abs(curCell.x - lastChunkCenter.x) >= 4 ||
            std::abs(curCell.z - lastChunkCenter.z) >= 4) {
            world.rebuildTerrainAround(terrainMesh, playerPos);
            lastChunkCenter = curCell;
            terrainDirty = false;
        }

        glm::mat4 proj = glm::perspective(glm::radians(60.0f), static_cast<float>(winW) / winH, 0.1f, VIEW_DISTANCE * 6.0f);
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

        float sunAngle = nowTime * 0.08f + 0.6f;
        glm::vec3 sunDir = glm::normalize(glm::vec3(
            std::cos(sunAngle) * 0.7f,
            0.55f + 0.35f * std::sin(sunAngle),
            std::sin(sunAngle) * 0.7f
        ));

        sky.render(proj, view, nowTime);

        voxelShader.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, world.atlasTexture());
        voxelShader.setInt("uAtlas", 0);
        voxelShader.setVec3("uSunDir", sunDir.x, sunDir.y, sunDir.z);
        voxelShader.setVec3("uHorizonColor", HORIZON_COLOR.r, HORIZON_COLOR.g, HORIZON_COLOR.b);
        voxelShader.setFloat("uFogDensity", 0.026f);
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

        inventory.render(uiShader, world.atlasTexture(), winW, winH, curX, curY, insideCube);
#if defined(__ANDROID__) || defined(ENABLE_TOUCH_UI)
        hudButtons.render(uiShader, winW, winH, inventory.isOpen(), !insideCube, inventory.selectedHotbarIndex());
#endif
        pauseMenu.render(uiShader, winW, winH, curX, curY);

        SDL_GL_SwapWindow(window);
    }

    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}