/**
 * brain_plugin.cpp - Dynamic Brain Plugin System Implementation
 *
 * Provides cross-platform dynamic loading of brain firmware as a shared
 * library. Supports hot-reloading: recompile brain.c and reload without
 * restarting simulation.
 */

#include "brain_plugin.h"
#include "../hal/arduino_hal.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#define BRAIN_LIB_EXT ".dll"
#define PATH_SEPARATOR "\\"
#else
#include <dlfcn.h>
#define BRAIN_LIB_EXT ".so"
#define PATH_SEPARATOR "/"
#endif

// Error message buffer
static char error_buffer[1024] = {0};
static time_t last_source_mtime = 0;

// Default output path for compiled brain library
static char default_output_path[512] = {0};

extern "C" {

// Forward declarations of built-in brain functions (fallback)
extern void setup(void) __attribute__((weak));
extern void loop(void) __attribute__((weak));

void brain_plugin_init(BrainPlugin *plugin) {
  if (!plugin)
    return;

  plugin->handle = nullptr;
  plugin->setup = nullptr;
  plugin->loop = nullptr;
  plugin->library_path[0] = '\0';
  plugin->is_loaded = false;

  error_buffer[0] = '\0';
  last_source_mtime = 0;

  // Set default output path
#ifdef _WIN32
  snprintf(default_output_path, sizeof(default_output_path),
           "build" PATH_SEPARATOR "brain_plugin" BRAIN_LIB_EXT);
#else
  snprintf(default_output_path, sizeof(default_output_path),
           "build" PATH_SEPARATOR "libbrain_plugin" BRAIN_LIB_EXT);
#endif
}

bool brain_plugin_compile(const char *source_path, const char *output_path) {
  if (!source_path || !output_path) {
    snprintf(error_buffer, sizeof(error_buffer),
             "Invalid source or output path");
    return false;
  }

  printf("[BrainPlugin] Compiling: %s -> %s\n", source_path, output_path);

  // Build compilation command
  char cmd[2048];

#ifdef _WIN32
  // Windows: Use MSVC or MinGW
  // Try MinGW first (more common for cross-platform projects)
  snprintf(cmd, sizeof(cmd),
           "gcc -shared -fPIC -O2 -DBRAIN_PLUGIN_BUILD "
           "-I src -I src/hal -I src/core "
           "-o \"%s\" \"%s\" "
           "-L build -lhal_plugin 2>&1",
           output_path, source_path);
#else
  // Linux/Unix: Use GCC
  snprintf(cmd, sizeof(cmd),
           "gcc -shared -fPIC -O2 -DBRAIN_PLUGIN_BUILD "
           "-I src -I src/hal -I src/core "
           "-o \"%s\" \"%s\" 2>&1",
           output_path, source_path);
#endif

  // Execute compilation
  FILE *fp = popen(cmd, "r");
  if (!fp) {
    snprintf(error_buffer, sizeof(error_buffer), "Failed to execute compiler");
    return false;
  }

  // Capture compiler output
  char compile_output[4096] = {0};
  size_t total_read = 0;
  while (fgets(compile_output + total_read,
               sizeof(compile_output) - total_read - 1, fp)) {
    total_read = strlen(compile_output);
  }

  int result = pclose(fp);

  if (result != 0) {
    snprintf(error_buffer, sizeof(error_buffer), "Compilation failed:\n%s",
             compile_output);
    printf("[BrainPlugin] Compilation error:\n%s\n", compile_output);
    return false;
  }

  // Update source modification time
  struct stat st;
  if (stat(source_path, &st) == 0) {
    last_source_mtime = st.st_mtime;
  }

  printf("[BrainPlugin] Compilation successful!\n");
  return true;
}

bool brain_plugin_load(BrainPlugin *plugin, const char *library_path) {
  if (!plugin || !library_path) {
    snprintf(error_buffer, sizeof(error_buffer), "Invalid plugin or path");
    return false;
  }

  // Unload any existing plugin first
  if (plugin->is_loaded) {
    brain_plugin_unload(plugin);
  }

  printf("[BrainPlugin] Loading: %s\n", library_path);

#ifdef _WIN32
  // Windows: LoadLibrary
  HMODULE handle = LoadLibraryA(library_path);
  if (!handle) {
    DWORD err = GetLastError();
    snprintf(error_buffer, sizeof(error_buffer),
             "Failed to load library: error code %lu", err);
    return false;
  }

  plugin->setup = (BrainSetupFunc)GetProcAddress(handle, "setup");
  plugin->loop = (BrainLoopFunc)GetProcAddress(handle, "loop");
  plugin->handle = handle;
#else
  // Linux: dlopen
  // Use RTLD_NOW to resolve all symbols immediately and catch errors
  void *handle = dlopen(library_path, RTLD_NOW);
  if (!handle) {
    snprintf(error_buffer, sizeof(error_buffer), "Failed to load library: %s",
             dlerror());
    return false;
  }

  // Clear any previous errors
  dlerror();

  plugin->setup = (BrainSetupFunc)dlsym(handle, "setup");
  const char *err = dlerror();
  if (err) {
    printf("[BrainPlugin] Warning: setup() not found: %s\n", err);
    plugin->setup = nullptr;
  }

  plugin->loop = (BrainLoopFunc)dlsym(handle, "loop");
  err = dlerror();
  if (err) {
    printf("[BrainPlugin] Warning: loop() not found: %s\n", err);
    plugin->loop = nullptr;
  }

  plugin->handle = handle;
#endif

  if (!plugin->setup || !plugin->loop) {
    snprintf(error_buffer, sizeof(error_buffer),
             "Library loaded but setup() or loop() not found");
    printf("[BrainPlugin] Warning: %s\n", error_buffer);
    // Continue anyway - partial load might still work
  }

  strncpy(plugin->library_path, library_path, sizeof(plugin->library_path) - 1);
  plugin->is_loaded = true;

  printf("[BrainPlugin] Plugin loaded successfully!\n");
  printf("[BrainPlugin] setup: %p, loop: %p\n", (void *)plugin->setup,
         (void *)plugin->loop);

  return true;
}

void brain_plugin_unload(BrainPlugin *plugin) {
  if (!plugin || !plugin->is_loaded)
    return;

  printf("[BrainPlugin] Unloading: %s\n", plugin->library_path);

#ifdef _WIN32
  if (plugin->handle) {
    FreeLibrary((HMODULE)plugin->handle);
  }
#else
  if (plugin->handle) {
    dlclose(plugin->handle);
  }
#endif

  plugin->handle = nullptr;
  plugin->setup = nullptr;
  plugin->loop = nullptr;
  plugin->library_path[0] = '\0';
  plugin->is_loaded = false;
}

bool brain_plugin_hot_reload(BrainPlugin *plugin, const char *source_path) {
  if (!plugin || !source_path) {
    snprintf(error_buffer, sizeof(error_buffer),
             "Invalid plugin or source path");
    return false;
  }

  printf("[BrainPlugin] === Hot Reload Started ===\n");

  const char *output_path = brain_plugin_get_default_output_path();

  // Unload current plugin
  brain_plugin_unload(plugin);

  // Recompile
  if (!brain_plugin_compile(source_path, output_path)) {
    printf("[BrainPlugin] Hot reload failed: compilation error\n");
    return false;
  }

  // Reload
  if (!brain_plugin_load(plugin, output_path)) {
    printf("[BrainPlugin] Hot reload failed: load error\n");
    return false;
  }

  printf("[BrainPlugin] === Hot Reload Complete ===\n");
  return true;
}

void brain_plugin_call_setup(BrainPlugin *plugin) {
  if (plugin && plugin->is_loaded && plugin->setup) {
    plugin->setup();
  } else if (setup) {
    // Fallback to built-in setup (weak symbol)
    setup();
  } else {
    printf("[BrainPlugin] Warning: No setup() function available\n");
  }
}

void brain_plugin_call_loop(BrainPlugin *plugin) {
  if (plugin && plugin->is_loaded && plugin->loop) {
    plugin->loop();
  } else if (loop) {
    // Fallback to built-in loop (weak symbol)
    loop();
  } else {
    // No-op if no loop available
  }
}

bool brain_plugin_source_modified(BrainPlugin *plugin,
                                  const char *source_path) {
  (void)plugin; // Unused but kept for API consistency

  if (!source_path)
    return false;

  struct stat st;
  if (stat(source_path, &st) != 0) {
    return false; // Can't stat file
  }

  if (last_source_mtime == 0) {
    last_source_mtime = st.st_mtime;
    return false; // First check, consider as not modified
  }

  return st.st_mtime > last_source_mtime;
}

const char *brain_plugin_get_default_output_path(void) {
  return default_output_path;
}

const char *brain_plugin_get_error(void) { return error_buffer; }

} // extern "C"
