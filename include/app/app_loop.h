#ifndef ORRERY_GL_INCLUDE_APP_APP_LOOP_H_
#define ORRERY_GL_INCLUDE_APP_APP_LOOP_H_

#include <string>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "app/app_state.h"
#include "render/grid_renderer.h"
#include "render/shader_program.h"
#include "render/sphere_renderer.h"
#include "render/trail_renderer.h"

void RunMainLoop(GLFWwindow* window,
                 AppState& state,
                 Program& program,
                 GridRenderer& grid_renderer,
                 TrailRenderer& trail_renderer,
                 SphereRenderer& sphere_renderer,
                 const std::string& screenshot_path);

#endif  // ORRERY_GL_INCLUDE_APP_APP_LOOP_H_
