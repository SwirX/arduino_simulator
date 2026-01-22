/**
 * brain_plugin.h - Dynamic Brain Plugin System
 *
 * This module allows the brain.c firmware to be compiled as a separate
 * shared library and loaded dynamically at runtime. This enables hot-reloading
 * of the brain code without recompiling the entire simulation.
 */

#ifndef BRAIN_PLUGIN_H
#define BRAIN_PLUGIN_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Plugin function types matching Arduino sketch interface
 */
typedef void (*BrainSetupFunc)(void);
typedef void (*BrainLoopFunc)(void);

/**
 * Brain plugin state
 */
typedef struct {
  void *handle;           // Platform-specific library handle
  BrainSetupFunc setup;   // Pointer to setup() function
  BrainLoopFunc loop;     // Pointer to loop() function
  char library_path[512]; // Path to the loaded library
  bool is_loaded;         // Whether a plugin is currently loaded
} BrainPlugin;

/**
 * Initialize the brain plugin system
 */
void brain_plugin_init(BrainPlugin *plugin);

/**
 * Compile the brain.c source into a shared library
 *
 * @param source_path Path to the brain.c source file
 * @param output_path Path where the compiled library will be placed
 * @return true on success, false on compilation error
 */
bool brain_plugin_compile(const char *source_path, const char *output_path);

/**
 * Load a brain plugin from a compiled shared library
 *
 * @param plugin Plugin state to populate
 * @param library_path Path to the .so/.dll file
 * @return true on success, false if loading fails
 */
bool brain_plugin_load(BrainPlugin *plugin, const char *library_path);

/**
 * Unload the current brain plugin
 *
 * @param plugin Plugin state to unload
 */
void brain_plugin_unload(BrainPlugin *plugin);

/**
 * Hot-reload the brain plugin (recompile and reload)
 *
 * @param plugin Plugin state
 * @param source_path Path to brain.c source
 * @return true on success, false on failure
 */
bool brain_plugin_hot_reload(BrainPlugin *plugin, const char *source_path);

/**
 * Call the brain's setup() function
 * Falls back to built-in setup if no plugin is loaded
 */
void brain_plugin_call_setup(BrainPlugin *plugin);

/**
 * Call the brain's loop() function
 * Falls back to built-in loop if no plugin is loaded
 */
void brain_plugin_call_loop(BrainPlugin *plugin);

/**
 * Check if the plugin source has been modified since last load
 */
bool brain_plugin_source_modified(BrainPlugin *plugin, const char *source_path);

/**
 * Get the default brain library output path
 */
const char *brain_plugin_get_default_output_path(void);

/**
 * Get the last compilation/load error message
 */
const char *brain_plugin_get_error(void);

#ifdef __cplusplus
}
#endif

#endif // BRAIN_PLUGIN_H
