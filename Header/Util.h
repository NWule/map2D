#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <string>
#include <vector>
int endProgram(std::string message);
unsigned int createShader(const char* vsSource, const char* fsSource);
unsigned loadImageToTexture(const char* filePath);
GLFWcursor* loadImageToCursor(const char* filePath);

void preprocessTexture(unsigned& texture, const char* filepath, int& outChannels);
GLFWcursor* loadImageToCursor(const char* filePath);

void formVAO(float* vertices, size_t size, unsigned int& VAO, int vertexAttribCount, int* attribSizes);