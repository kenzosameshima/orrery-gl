#ifndef ORRERY_GL_INCLUDE_APP_APP_H_
#define ORRERY_GL_INCLUDE_APP_APP_H_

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
void FocusOnBody(AppState& state, int index);
void UpdateCameraView(AppState& state);

void MouseMoveCallback(GLFWwindow* window, double xpos, double ypos);
void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
void WindowFocusCallback(GLFWwindow* window, int focused);

void EnsureBodyVisuals(SimulationState& simulation);
void UpdateBodyTrails(SimulationState& simulation, double simulated_delta_time);
void ConvertToBarycentricFrame(std::vector<Body>& bodies);

#endif  // ORRERY_GL_INCLUDE_APP_APP_H_
