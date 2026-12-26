#ifndef ORRERY_GL_INCLUDE_APP_EXECUTABLE_PATH_H_
#define ORRERY_GL_INCLUDE_APP_EXECUTABLE_PATH_H_

#include <filesystem>

// The folder holding the running program, however it was started. Assets live
// beside it. Falls back to the working directory if the system cannot tell.
[[nodiscard]] std::filesystem::path ExecutableDirectory();

#endif  // ORRERY_GL_INCLUDE_APP_EXECUTABLE_PATH_H_
