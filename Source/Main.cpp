// main.cpp
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include "../Header/Util.h"
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <chrono>
#include <thread>

// Globals
float mapCenterOffsetX = 0.0f;
float mapCenterOffsetY = 0.0f;
float totalDistanceWalking = 0.0f;
float totalDistanceMeasuring = 0.0f;
const float MOVEMENT_SPEED = 0.01f;
int currentMode = 0; // 0=Walking,1=Measuring
int screenWidth = 800, screenHeight = 800;

unsigned int mapVAO = 0, pinVAO = 0, lineVAO = 0;
unsigned int mapTexture = 0, pinTexture = 0;
unsigned int textureShader = 0, lineShader = 0;
unsigned int lineVBO = 0;

double lastModeChangeTime = 0.0;
const double MODE_CHANGE_DELAY = 0.5;

std::vector<float> measuringPoints; // stored in texture-space coords (0..1)
unsigned int iconWalkingTex = 0, iconMeasuringTex = 0;

GLFWcursor* compassCursor = nullptr;

int mapChannels = 3;
int pinChannels = 4;
int iconWalkingChannels = 4;
int iconMeasuringChannels = 4;
int textChannels = 4;

const float walkingScale = 10.0f;   // when walking we zoom into a small area
const float measuringScale = 1.0f;  // when measuring show full map

unsigned int pointVAO = 0;
unsigned int pointVBO = 0;
unsigned int fontTex = 0;
unsigned int textShader = 0;
unsigned int textVAO = 0, textVBO = 0;

// Utils
std::string formatTitle(const std::string& base, float distance) {
    std::ostringstream ss;
    ss << base << " | Distance: " << std::fixed << std::setprecision(3) << distance;
    return ss.str();
}

// --- Input ---
void setMode(int newMode) {
    currentMode = newMode;
    std::cout << "Mode set to: " << (currentMode == 0 ? "Walking" : "Measuring") << std::endl;
}

int hitTestPoint(const std::vector<float>& pts, float xTex, float yTex, float threshold = 0.03f) {
    // pts stored as [x0,y0,x1,y1,...] in texture space (0..1)
    for (size_t i = 0; i + 1 < pts.size(); i += 2) {
        float dx = pts[i] - xTex;
        float dy = pts[i + 1] - yTex;
        if (std::sqrt(dx * dx + dy * dy) <= threshold) return (int)(i / 2);
    }
    return -1;
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    double curTime = glfwGetTime();
    if (key == GLFW_KEY_R && action == GLFW_PRESS && curTime - lastModeChangeTime > MODE_CHANGE_DELAY) {
        setMode(1 - currentMode);
        lastModeChangeTime = curTime;
    }
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
}

void mouse_callback(GLFWwindow* window, int button, int action, int mods) {
    double xpos, ypos;
    glfwGetCursorPos(window, &xpos, &ypos);

    // convert to texture space 0..1 (top-left origin -> y down, so invert y)
    float xTex = (float)(xpos / screenWidth);       // 0..1 left->right
    float yTex = 1.0f - (float)(ypos / screenHeight); // 0..1 bottom->top

    const float iconCX = 0.05f, iconCY = 0.95f, iconSize = 0.12f;
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        // click on HUD icon (texture-space coords)
        if (xTex > iconCX - iconSize / 2 && xTex < iconCX + iconSize / 2 &&
            yTex > iconCY - iconSize / 2 && yTex < iconCY + iconSize / 2) {
            setMode(1 - currentMode);
            return;
        }
    }

    if (currentMode == 1 && button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        int idx = hitTestPoint(measuringPoints, xTex, yTex, 0.02f); // threshold in texture-space
        if (idx >= 0) {
            size_t i = idx * 2;
            // remove point
            measuringPoints.erase(measuringPoints.begin() + i, measuringPoints.begin() + i + 2);

            // recalc total distance
            totalDistanceMeasuring = 0.0f;
            for (size_t j = 2; j + 1 < measuringPoints.size(); j += 2) {
                float dx = measuringPoints[j] - measuringPoints[j - 2];
                float dy = measuringPoints[j + 1] - measuringPoints[j - 1];
                totalDistanceMeasuring += std::sqrt(dx * dx + dy * dy);
            }
        }
        else {
            // add point
            if (!measuringPoints.empty()) {
                float dx = xTex - measuringPoints[measuringPoints.size() - 2];
                float dy = yTex - measuringPoints[measuringPoints.size() - 1];
                totalDistanceMeasuring += std::sqrt(dx * dx + dy * dy);
            }
            measuringPoints.push_back(xTex);
            measuringPoints.push_back(yTex);
        }
    }
}

// Render full-screen textured map (shader converts texture coords -> NDC using uScale/uOffset)
void drawMap(unsigned shader, unsigned VAO, unsigned tex, float offsetX, float offsetY, float scale) {
    glUseProgram(shader);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(shader, "uTexture"), 0);
    glUniform1i(glGetUniformLocation(shader, "isHUD"), 0);

    // shader expects uScale (how texture-space maps to NDC)
    glUniform2f(glGetUniformLocation(shader, "uScale"), scale, scale);
    glUniform2f(glGetUniformLocation(shader, "uOffset"), offsetX, offsetY);

    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

// pin drawn in center (HUD-like) using same texture shader but isHUD = 1
void drawPin(unsigned shader, unsigned VAO, unsigned tex) {
    glUseProgram(shader);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(shader, "uTexture"), 0);
    glUniform1i(glGetUniformLocation(shader, "isHUD"), 1);

    glUniform2f(glGetUniformLocation(shader, "uOffset"), 0.0f, 0.0f);
    glUniform2f(glGetUniformLocation(shader, "uScale"), 0.08f, 0.08f);

    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void drawHUDIcon(unsigned shader, unsigned VAO, unsigned tex, float centerX, float centerY, float sizeN) {
    glUseProgram(shader);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(shader, "uTexture"), 0);
    glUniform1i(glGetUniformLocation(shader, "isHUD"), 1);

    glUniform2f(glGetUniformLocation(shader, "uScale"), sizeN, sizeN);
    glUniform2f(glGetUniformLocation(shader, "uOffset"), centerX, centerY);

    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

// pts vector is in texture-space (0..1). Pass uScale/uOffset so shader maps points correctly.
void drawLines(unsigned shader, const std::vector<float>& pts, float uScaleX, float uScaleY, float uOffsetX, float uOffsetY) {
    if (pts.size() < 4) return;

    // upload pts directly (texture-space coords 0..1)
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(float), pts.data(), GL_DYNAMIC_DRAW);

    glUseProgram(shader);
    // color: green
    GLint locColor = glGetUniformLocation(shader, "uColor");
    if (locColor >= 0) glUniform4f(locColor, 0.0f, 1.0f, 0.0f, 1.0f);

    glUniform2f(glGetUniformLocation(shader, "uOffset"), uOffsetX, uOffsetY);
    glUniform2f(glGetUniformLocation(shader, "uScale"), uScaleX, uScaleY);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glLineWidth(3.0f);
    glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)(pts.size() / 2));
}

// draw points as GL_POINTS; pts in texture-space (0..1)
void drawPoints(unsigned shader, const std::vector<float>& pts, float uScaleX, float uScaleY, float uOffsetX, float uOffsetY) {
    if (pts.empty()) return;

    glBindVertexArray(pointVAO);
    glBindBuffer(GL_ARRAY_BUFFER, pointVBO);
    glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(float), pts.data(), GL_DYNAMIC_DRAW);

    glUseProgram(shader);
    GLint locColor = glGetUniformLocation(shader, "uColor");
    if (locColor >= 0) glUniform4f(locColor, 1.0f, 1.0f, 1.0f, 1.0f);

    glUniform2f(glGetUniformLocation(shader, "uOffset"), uOffsetX, uOffsetY);
    glUniform2f(glGetUniformLocation(shader, "uScale"), uScaleX, uScaleY);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glPointSize(10.0f);
    glDrawArrays(GL_POINTS, 0, (GLsizei)(pts.size() / 2));
}

void drawText(const std::string& text, float startX, float startY, float size) {
    if (textureShader == 0 || fontTex == 0) return;

    // Use the WORKING texture shader instead of textShader
    glUseProgram(textureShader);

    // Bind font texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    glUniform1i(glGetUniformLocation(textureShader, "uTexture"), 0);

    // Set HUD mode for positioning
    glUniform1i(glGetUniformLocation(textureShader, "isHUD"), 1);

    glBindVertexArray(textVAO);
    glBindBuffer(GL_ARRAY_BUFFER, textVBO);

    const int cols = 16;
    const float cell = 1.0f / cols;

    float x = startX;
    float y = startY;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (char c : text) {
        if (c < 32 || c > 126) continue;

        int index = c - 32;
        int col = index % cols;
        int row = index / cols;

        float u0 = col * cell;
        float v0 = 1.0f - (row + 1) * cell; 
        float u1 = (col + 1) * cell;
        float v1 = 1.0f - row * cell;      

        // Two triangles per character
        float vertices[] = {
            // Triangle 1
            x, y + size,    u0, v0,  
            x, y,           u0, v1, 
            x + size, y,    u1, v1,  

            // Triangle 2
            x, y + size,    u0, v0,  
            x + size, y,    u1, v1, 
            x + size, y + size, u1, v0   
        };

        glUniform2f(glGetUniformLocation(textureShader, "uScale"), 1.0f, 1.0f);
        glUniform2f(glGetUniformLocation(textureShader, "uOffset"), 0.0f, 0.0f);

        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        x += size * 0.7f; 
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    static float lastDistance = -1.0f;
    float currentDistance = currentMode == 0 ? totalDistanceWalking : totalDistanceMeasuring;

    // Only print when distance changes
    if (std::abs(currentDistance - lastDistance) > 0.001f) {
        std::cout << "Distance: " << std::fixed << std::setprecision(3) << currentDistance
            << " (" << (currentMode == 0 ? "Walking" : "Measuring") << " mode)" << std::endl;
        lastDistance = currentDistance;
    }
}

int main() {
    if (!glfwInit()) return endProgram("GLFW init failed");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(mon);
    screenWidth = mode->width;
    screenHeight = mode->height;

    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "2D Map", mon, NULL);
    if (!window) return endProgram("Window failed");

    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, key_callback);
    glfwSetMouseButtonCallback(window, mouse_callback);

    // cursor = compass
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    compassCursor = loadImageToCursor("Resources/compass.png");
    if (compassCursor) glfwSetCursor(window, compassCursor);

    if (glewInit() != GLEW_OK) return endProgram("GLEW init failed");
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Shaders
    textureShader = createShader("Shaders/map.vert", "Shaders/map.frag");  
    lineShader = createShader("Shaders/points.vert", "Shaders/points.frag"); 
    textShader = createShader("Shaders/text.vert", "Shaders/text.frag");


    // VAO for map (pos + uv)
    float quadVertsMap[] = {
        -1.0f,  1.0f, 0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f
    };
    int quadMAttribs[] = { 2,2 };
    formVAO(quadVertsMap, sizeof(quadVertsMap), mapVAO, 2, quadMAttribs);

    // VAO for pin/HUD icons (pos + uv)
    float quadVertsPin[] = {
        -0.5f,  0.5f, 0.0f, 1.0f,
        -0.5f, -0.5f, 0.0f, 0.0f,
         0.5f, -0.5f, 1.0f, 0.0f,
         0.5f,  0.5f, 1.0f, 1.0f
    };
    formVAO(quadVertsPin, sizeof(quadVertsPin), pinVAO, 2, quadMAttribs);

    // Line VBO/VAO (single attribute: vec2 texture-space coords)
    glGenVertexArrays(1, &lineVAO);
    glGenBuffers(1, &lineVBO);
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Point VBO/VAO (same layout as lines)
    glGenVertexArrays(1, &pointVAO);
    glGenBuffers(1, &pointVBO);
    glBindVertexArray(pointVAO);
    glBindBuffer(GL_ARRAY_BUFFER, pointVBO);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    glGenVertexArrays(1, &textVAO);
    glGenBuffers(1, &textVBO);

    glBindVertexArray(textVAO);
    glBindBuffer(GL_ARRAY_BUFFER, textVBO);

    // 4 floats po vertexu: x,y,u,v
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);          // position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float))); // uv
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    // Textures
    preprocessTexture(mapTexture, "Resources/novi-sad-map-0.jpg", mapChannels);
    preprocessTexture(pinTexture, "Resources/pin.png", pinChannels);
    preprocessTexture(iconWalkingTex, "Resources/walking.png", iconWalkingChannels);
    preprocessTexture(iconMeasuringTex, "Resources/ruler.png", iconMeasuringChannels);

    preprocessTexture(fontTex, "Resources/font_0.png", textChannels);

    const double targetFrameTime = 1.0 / 75.0;  // 75 FPS
    static auto lastFrameTime = std::chrono::high_resolution_clock::now();

    // main loop
    while (!glfwWindowShouldClose(window)) {
        auto currentTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = currentTime - lastFrameTime;

        // Frame limiter
        if (elapsed.count() < targetFrameTime) {
            std::this_thread::sleep_for(
                std::chrono::duration<double>(targetFrameTime - elapsed.count())
            );
        }

        lastFrameTime = std::chrono::high_resolution_clock::now();

        if (currentMode == 0) {
            float deltaX = 0.0f, deltaY = 0.0f;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) deltaX = MOVEMENT_SPEED;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) deltaX = -MOVEMENT_SPEED;
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) deltaY = -MOVEMENT_SPEED;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) deltaY = MOVEMENT_SPEED;
            if (deltaX != 0.0f || deltaY != 0.0f) {
                mapCenterOffsetX += deltaX;
                mapCenterOffsetY += deltaY;
                totalDistanceWalking += std::sqrt(deltaX * deltaX + deltaY * deltaY);
            }
        }

        glClear(GL_COLOR_BUFFER_BIT);

        float curScaleX = (currentMode == 0) ? walkingScale : measuringScale;
        float curScaleY = (currentMode == 0) ? walkingScale * ((float)screenHeight / (float)screenWidth) : measuringScale;
        float curOffsetX = (currentMode == 0) ? mapCenterOffsetX : 0.0f;
        float curOffsetY = (currentMode == 0) ? mapCenterOffsetY : 0.0f;

        drawMap(textureShader, mapVAO, mapTexture, curOffsetX, curOffsetY, curScaleX);

        if (!measuringPoints.empty()) {
            drawLines(lineShader, measuringPoints, curScaleX, curScaleX, curOffsetX, curOffsetY);
            drawPoints(lineShader, measuringPoints, curScaleX, curScaleX, curOffsetX, curOffsetY);
        }

        if (currentMode == 0) drawPin(textureShader, pinVAO, pinTexture);

        // HUD icon
        const float iconCX = -0.9f, iconCY = 0.9f, iconSize = 0.12f;
        if (currentMode == 0)
            drawHUDIcon(textureShader, pinVAO, iconWalkingTex, iconCX, iconCY, iconSize);
        else
            drawHUDIcon(textureShader, pinVAO, iconMeasuringTex, iconCX, iconCY, iconSize);
        
        drawText("Mode: " + std::string(currentMode == 0 ? "Walking" : "Measuring"), -0.70f, 0.85f, 0.05f);

        drawText("Distance: " + std::to_string(
            currentMode == 0 ? totalDistanceWalking : totalDistanceMeasuring), -0.70f, 0.78f, 0.05f);

        // title
        if (currentMode == 0)
            glfwSetWindowTitle(window, formatTitle("2D Map Project - Walking", totalDistanceWalking).c_str());
        else
            glfwSetWindowTitle(window, formatTitle("2D Map Project - Measuring", totalDistanceMeasuring).c_str());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // cleanup
    glDeleteProgram(textureShader);
    glDeleteProgram(lineShader);
    glDeleteVertexArrays(1, &mapVAO);
    glDeleteVertexArrays(1, &pinVAO);
    glDeleteVertexArrays(1, &lineVAO);
    glDeleteVertexArrays(1, &pointVAO);
    glDeleteBuffers(1, &lineVBO);
    glDeleteBuffers(1, &pointVBO);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
