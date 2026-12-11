// renderer_utils.cpp
#include "renderer_utils.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace {

std::string makeLineShader(const char* body, bool isFrag) {
    std::string s;
#if defined(__ANDROID__) || defined(USE_GLES3)
    s += "#version 300 es\n";
    if (isFrag) s += "precision mediump float;\n";
#else
    s += "#version 330 core\n";
#endif
    s += body;
    return s;
}

const char* LINE_VS_BODY = R"(
layout (location = 0) in vec3 aPos;
uniform mat4 uMVP;
void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* LINE_FS_BODY = R"(
out vec4 FragColor;
uniform vec4 uLineColor;
void main() {
    FragColor = uLineColor;
}
)";

} // namespace

BlockHighlightBox::~BlockHighlightBox() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
}

bool BlockHighlightBox::init() {const std::string vs = makeLineShader(LINE_VS_BODY, false);
    const std::string fs = makeLineShader(LINE_FS_BODY, true);
    if (!lineShader_.compile(vs.c_str(), fs.c_str())) {
        return false;
    }

    // مكعب سلكي (24 رأس = 12 حافة) بنصف ضلع 0.5025f ليظهر بحجم 1.005f حول بلوكة بطول 1.0f
    const float h = CELL_SIZE * 0.5025f;
    const glm::vec3 p[8] = {
        {-h, -h, -h}, { h, -h, -h}, { h,  h, -h}, {-h,  h, -h},
        {-h, -h,  h}, { h, -h,  h}, { h,  h,  h}, {-h,  h,  h}
    };
    const int edgeIdx[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };

    glm::vec3 lineVerts[24];
    for (int i = 0; i < 12; ++i) {
        lineVerts[i * 2 + 0] = p[edgeIdx[i][0]];
        lineVerts[i * 2 + 1] = p[edgeIdx[i][1]];
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(lineVerts), lineVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), reinterpret_cast<void*>(0));
    glBindVertexArray(0);

    return true;
}

void BlockHighlightBox::draw(const glm::mat4& viewProj, const glm::ivec3& blockCoord) {
    glm::vec3 center(blockCoord.x * CELL_SIZE, blockCoord.y * CELL_SIZE, blockCoord.z * CELL_SIZE);
    glm::mat4 model = glm::translate(glm::mat4(1.0f), center);
    glm::mat4 mvp = viewProj * model;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glLineWidth(2.0f);

    lineShader_.use();
    lineShader_.setMat4("uMVP", glm::value_ptr(mvp));
    lineShader_.setVec4("uLineColor", 1.0f, 0.94f, 0.35f, 0.95f);

    glBindVertexArray(vao_);
    glDrawArrays(GL_LINES, 0, 24);
    glBindVertexArray(0);

    glDisable(GL_BLEND);
}