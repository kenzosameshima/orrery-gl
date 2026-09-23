#ifndef GRAVITY_SIM_INCLUDE_APP_APP_H_
#define GRAVITY_SIM_INCLUDE_APP_APP_H_

#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "app/app_state.h"
#include "physics/body.h"

void UpdateProjection(GLFWwindow* window, AppState& state);
void ToggleFullscreen(GLFWwindow* window, AppState& state);
void OnFramebufferResize(GLFWwindow* window, int width, int height);

InputIntent GatherInputIntent(GLFWwindow* window, AppState& state);
void ApplyInputIntent(GLFWwindow* window,
                      const InputIntent& intent,
                      AppState& state);
void UpdateCameraView(AppState& state);

void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
void MouseMoveCallback(GLFWwindow* window, double xpos, double ypos);
void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
void WindowFocusCallback(GLFWwindow* window, int focused);

void EnsureBodyVisuals(SimulationState& simulation);
void UpdateBodyTrails(SimulationState& simulation, double simulated_delta_time);
void ConvertToBarycentricFrame(std::vector<Body>& bodies);

#endif  // GRAVITY_SIM_INCLUDE_APP_APP_H_
