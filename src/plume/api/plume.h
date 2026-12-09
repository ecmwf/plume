/*
 * (C) Copyright 2023- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence Version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 *
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation nor
 * does it submit to any jurisdiction.
 */
#pragma once

#if defined(__cplusplus)
extern "C" {
#endif

#include <stdbool.h>

/* Plume C-interface */


/* Return Codes */
enum PlumeErrorValues
{
    PLUME_SUCCESS                 = 0,
    PLUME_ERROR_GENERAL_EXCEPTION = 1,
    PLUME_ERROR_UNKNOWN_EXCEPTION = 2
};

/**
 * @brief  Returns a human-readable error message for the
 * last error given an error code
 *
 * \param err Error code
 * \returns Error message
 */
const char* plume_error_string(int err);

/** @brief Error handler callback function signature
 *
 * \param context Error handler context
 * \param error_code Error code
 */
typedef void (*plume_failure_handler_t)(void* context, int error_code);

/**
 * @brief Sets an error handler which will be called on error
 * with the supplied context and an error code
 *
 * \param handler Error handler function
 * \param context Error handler context
 *
 * To be called like so:
 *
 *     void handle_failure(void* context, int error_code) {
 *        fprintf(stderr, "Error: %s\n", plume_error_string(error_code));
 *        clean_up();
 *        exit(1);
 *    }
 *    plume_set_failure_handler(handle_failure, NULL);
 */
int plume_set_failure_handler(plume_failure_handler_t handler, void* context);
// --------------------------------------------------------------------------------------


/* --- Plume handles --- */
struct plume_protocol_handle_t;
typedef struct plume_protocol_handle_t plume_protocol_handle_t;

struct plume_manager_handle_t;
typedef struct plume_manager_handle_t plume_manager_handle_t;

struct plume_data_handle_t;
typedef struct plume_data_handle_t plume_data_handle_t;


/* --- Plume Library --- */

/**
 * @brief Initialise
 *
 * @param argc argc
 * @param argv argv
 * @return Error code
 */
int plume_initialise(int argc, char** argv);

/**
 * @brief Finalise the handle
 *
 * @return Error code
 */
int plume_finalise();


/* --- Plume Protocol --- */
int plume_protocol_create_handle(plume_protocol_handle_t** h);
int plume_protocol_offer_int(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_bool(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_float(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_double(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_atlas_field(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);

/* Writable-offer variants: the model declares that plugins may write back to these parameters. */
int plume_protocol_offer_int_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_bool_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_float_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_double_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);
int plume_protocol_offer_atlas_field_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment);

/**
 * @brief Offer a param with a hook scope and/or an access mode (generic form of the functions above)
 *
 * The plume_protocol_offer_<type> and plume_protocol_offer_<type>_writable functions are shorthands for this one
 * (unscoped, read-only or writable). Offering the same param several times merges the definitions per hook point,
 * with "writable wins" at each hook point: e.g. offering "P" writable at "H1" and then read-only at "H2" makes it
 * writable at H1 and read-only at H2.
 *
 * @param h Handle
 * @param name Name of the param
 * @param avail Availability ("always", "on-request")
 * @param comment Human-readable description of the param
 * @param writable Whether plugins may write the param back at these hook points
 * @param hooks Comma-separated list of the hook points the param is offered at (e.g. "wam,gp-model"). NULL or an
 *        empty string mean every hook point the model registers. Otherwise it must name at least one hook point,
 *        and each one must be registered (plume_protocol_offer_hook) by the time negotiation happens.
 * @return Error code
 */
int plume_protocol_offer_int_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks);
int plume_protocol_offer_bool_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks);
int plume_protocol_offer_float_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks);
int plume_protocol_offer_double_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks);
int plume_protocol_offer_atlas_field_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks);

/**
 * @brief Register a hook point that the model is able to call Plume from
 *
 * The default hook point is always registered, so a model that never calls this can still be
 * used by plugins that do not request any specific hook point.
 *
 * @param h Handle
 * @param name Name of the hook point
 * @param comment Human-readable description of the hook point
 * @return Error code
 */
int plume_protocol_offer_hook(plume_protocol_handle_t* h, const char* name, const char* comment);

int plume_protocol_delete_handle(plume_protocol_handle_t* h);

/* --- Plume Manager --- */

/**
 * @brief Create a plume manager handle
 *
 * @param h Handle
 * @return Error code
 */
int plume_manager_create_handle(plume_manager_handle_t** h);

/**
 * @brief create data handle from existing data
 *
 */

/**
 * @brief create data handle from existing data
 *
 * @param h Handle
 * @param cptr ptr to existing data
 * @return Error code
 */
int plume_data_create_handle_from_ptr(plume_data_handle_t** h, void* cptr);

/**
 * @brief Configure the manager with a configuration file
 *
 * @param h Handle
 * @param config_path Path to manager configuration file
 * @return Error code
 */
int plume_manager_configure(plume_manager_handle_t* h, const char* config_path);

/**
 * @brief Configure the manager with a configuration string
 *
 * @param h Handle
 * @param config_string manager configuration string
 * @return Error code
 */
int plume_manager_configure_from_string(plume_manager_handle_t* h, const char* config_string);

/**
 * @brief Load all the plugins
 *
 * @param h Handle
 * @param config_path Path to manager configuration file
 * @param field_catalogue catalogue of available fields
 * @return Error code
 */
int plume_manager_negotiate(plume_manager_handle_t* h, plume_protocol_handle_t* p);

/**
 * @brief Feed data to active plugins
 *
 * @param h Handle
 * @param fdata Handle of data
 * @return Error code
 */
int plume_manager_feed_plugins(plume_manager_handle_t* h, plume_data_handle_t* fdata);

/**
 * @brief Fields requested by all activate plugins
 *
 * @param h Handle
 * @param str_in CSV string of active fields (caller must free with plume_free_string)
 * @return Error code
 */
int plume_manager_active_fields(plume_manager_handle_t* h, char** str_in);

/**
 * @brief Fields requested by all activate plugins (as catalogue)
 *
 * @param h Handle
 * @param data_catalogue_ptr Catalogue of data
 * @param active_data_catalogue Catalogue of active data
 * @return Error code
 */
int plume_manager_active_data_catalogue(plume_manager_handle_t* h, void** active_data_catalogue);

/**
 * @brief Checks if a Specific parameter has been requested
 * 
 * @param h 
 * @param name 
 * @param requested 
 * @return int 
 */
int plume_manager_is_param_requested(plume_manager_handle_t* h, const char* name, bool* requested);

/** * @brief Check if a plugin is activated
 *
 * @param h Handle
 * @param name Name of plugin
 * @param activated Pointer to boolean indicating if plugin is activated
 * @return Error code
 */
int plume_manager_is_plugin_activated(plume_manager_handle_t* h, const char* name, bool* activated);

/**
 * @brief Params requested by the active plugins bound to a specific hook point
 *
 * @param h Handle
 * @param hook Name of the hook point
 * @param derived When false, only the params that the model is expected to provide are reported
 * @param str_in CSV string of active params
 * @return Error code
 */
int plume_manager_active_params_at_hook(plume_manager_handle_t* h, const char* hook, bool derived, char** str_in);

/**
 * @brief Checks if a specific parameter has been requested at a specific hook point
 *
 * @param h Handle
 * @param name Name of parameter
 * @param hook Name of the hook point
 * @param requested Pointer to boolean indicating if the parameter is requested at that hook point
 * @return Error code
 */
int plume_manager_is_param_requested_at_hook(plume_manager_handle_t* h, const char* name, const char* hook,
                                             bool* requested);

/**
 * @brief Check if any active plugin is bound to a hook point
 *
 * @param h Handle
 * @param name Name of the hook point
 * @param active Pointer to boolean indicating if any plugin is bound to the hook point
 * @return Error code
 */
int plume_manager_is_hook_active(plume_manager_handle_t* h, const char* name, bool* active);

/**
 * @brief Get the params that the active plugins may write back at a hook point (after negotiation)
 *
 * Lets the model know in advance which params it may have to copy back (and acknowledge) after calling
 * plume_manager_run_hook for this hook point.
 *
 * @param h Handle
 * @param hook Name of a registered hook point
 * @param names Output: comma-separated param names, possibly empty (caller must free with plume_free_string)
 * @return Error code (failure if the hook point is not registered)
 */
int plume_manager_writable_params_at_hook(plume_manager_handle_t* h, const char* hook, char** names);

/**
 * @brief Hook points registered by the model (always includes the default one)
 *
 * @param h Handle
 * @param str_in CSV string of registered hook points
 * @return Error code
 */
int plume_manager_registered_hooks(plume_manager_handle_t* h, char** str_in);

/**
 * @brief Run all plugins bound to the default hook point
 *
 * @param h Handle
 * @return Error code
 */
int plume_manager_run(plume_manager_handle_t* h);

/**
 * @brief Run the plugins bound to a specific hook point
 *
 * @param h Handle
 * @param hook Name of the hook point
 * @return Error code
 */
int plume_manager_run_hook(plume_manager_handle_t* h, const char* hook);

/**
 * @brief Teardown plugins
 * 
 * @param h 
 * @return int 
 */
int plume_manager_teardown(plume_manager_handle_t* h);

/**
 * @brief Destroy the plume manager handle
 *
 * @param h Handle
 * @return Error code
 */
int plume_manager_delete_handle(plume_manager_handle_t* h);




/* --- Plume Data --- */

/**
 * @brief Create a plume data handle
 *
 * @param h Handle
 * @return Error code
 */
int plume_data_create_handle_t(plume_data_handle_t** h);

/**
 * @brief Delete a plume data handle
 *
 * @param h Handle
 * @return Error code
 */
int plume_data_delete_handle(plume_data_handle_t* h);



/* ----------------- Data creators ----------------- */
/**
 * @brief Create parameters (int)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param Parameter
 * @return Error code
 */
int plume_data_create_int(plume_data_handle_t* h, const char* name, int param);

/**
 * @brief Create parameters (bool)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_create_bool(plume_data_handle_t* h, const char* name, bool param);

/**
 * @brief Create parameters (float)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_create_float(plume_data_handle_t* h, const char* name, float param);

/**
 * @brief Create parameters (double)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_create_double(plume_data_handle_t* h, const char* name, double param);


/* ----------------- Data updaters ----------------- */
/**
 * @brief Update parameters (int)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param Parameter
 * @return Error code
 */
int plume_data_update_int(plume_data_handle_t* h, const char* name, int param);

/**
 * @brief Update parameters (bool)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_update_bool(plume_data_handle_t* h, const char* name, bool param);

/**
 * @brief Update parameters (float)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_update_float(plume_data_handle_t* h, const char* name, float param);

/**
 * @brief Update parameters (double)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_update_double(plume_data_handle_t* h, const char* name, double param);




/* ----------------- Data providers ----------------- */
/**
 * @brief Insert parameters (int)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_provide_int(plume_data_handle_t* h, const char* name, int* param);

/**
 * @brief Insert parameters (bool)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_provide_bool(plume_data_handle_t* h, const char* name, bool* param);

/**
 * @brief Insert parameters (float)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_provide_float(plume_data_handle_t* h, const char* name, float* param);

/**
 * @brief Insert parameters (double)
 *
 * @param h Handle
 * @param name Name of parameter
 * @param param parameter
 * @return Error code
 */
int plume_data_provide_double(plume_data_handle_t* h, const char* name, double* param);

/**
 * @brief Insert Atlas Field
 *
 * @param h Handle
 * @param name Name of field
 * @param ptr Pointer to Field
 * @return Error code
 */
int plume_data_provide_atlas_field_shared(plume_data_handle_t* h, const char* name, void* ptr);

/**
 * @brief C pointer of a selected field
 *
 * @param h
 * @param name
 * @param ptr
 * @return int
 */
int plume_data_get_shared_atlas_field(plume_data_handle_t* h, const char* name, void** ptr);


/* ----------------- Data view "updaters" (Plugin API) ----------------- */
/**
 * @brief Get (int)
 *
 * @param h
 * @param name
 * @param val
 * @return int
 */
int plume_data_get_int(plume_data_handle_t* h, const char* name, int* val);

/**
 * @brief Get (bool)
 *
 * @param h
 * @param name
 * @param val
 * @return int
 */
int plume_data_get_bool(plume_data_handle_t* h, const char* name, bool* val);

/**
 * @brief Get (float)
 *
 * @param h
 * @param name
 * @param val
 * @return int
 */
int plume_data_get_float(plume_data_handle_t* h, const char* name, float* val);

/**
 * @brief Get (double)
 *
 * @param h
 * @param name
 * @param val
 * @return int
 */
int plume_data_get_double(plume_data_handle_t* h, const char* name, double* val);


/* ----------------- Utils ----------------- */
/**
 * @brief Print plume data
 *
 * @param h Handle
 * @return Error code
 */
int plume_data_print(plume_data_handle_t* h);

/**
 * @brief Set params updated flag
 *
 * @param h Handle
 * @param count Number of parameters updated
 * @param names The names of the updated parameters
 * @return Error code
 */
int plume_data_set_updated(plume_data_handle_t* h, const int count, const char** names);


/* ----------------- Write-back API (Plugin write / Model handshake) ----------------- */

/**
 * @brief Write an int parameter back to the model (plugin-side API).
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param val Value to write
 * @return Error code
 */
int plume_data_write_int(plume_data_handle_t* h, const char* name, int val);

/**
 * @brief Write a bool parameter back to the model (plugin-side API).
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param val Value to write
 * @return Error code
 */
int plume_data_write_bool(plume_data_handle_t* h, const char* name, bool val);

/**
 * @brief Write a float parameter back to the model (plugin-side API).
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param val Value to write
 * @return Error code
 */
int plume_data_write_float(plume_data_handle_t* h, const char* name, float val);

/**
 * @brief Write a double parameter back to the model (plugin-side API).
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param val Value to write
 * @return Error code
 */
int plume_data_write_double(plume_data_handle_t* h, const char* name, double val);

/**
 * @brief Write an Atlas field back to the model (plugin-side API).
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param ptr Pointer to atlas::Field::Implementation until PLUME-59
 * @return Error code
 */
int plume_data_write_atlas_field(plume_data_handle_t* h, const char* name, void* ptr);

/**
 * @brief Begin an in-place write-back scope for an Atlas field (plugin-side API).
 *
 * Stages the write with the authorisation tracker (fails if the plugin is not authorised or the single-writer
 * policy is violated) and returns an opaque scope handle plus the staged field's Implementation pointer. The
 * returned pointer aliases the model's own buffer, so the caller can mutate it in place (no copy) and then finalise
 * with plume_data_write_scope_commit. This is the copy-free counterpart of plume_data_write_atlas_field.
 *
 * @note This (and plume_data_write_atlas_field) is the authorised write-back path: staging runs the tracker's
 *       authorisation/policy check, signals the model, and records an audit of writing plugins. Mutating a field
 *       obtained from plume_data_get_shared_atlas_field bypasses all of that (unauthorised, unsignalled, untraced).
 *       On the C/Fortran boundary this is convention-enforced only, not structural.
 *
 * @param h Handle (filtered plugin view — consumer identity carried internally)
 * @param name Parameter name
 * @param scope_out Output: opaque write-scope handle (finalise with plume_data_write_scope_commit)
 * @param field_ptr_out Output: pointer to the staged atlas::Field::Implementation (the model's own buffer)
 * @return Error code
 */
int plume_data_write_scope_begin(plume_data_handle_t* h, const char* name, void** scope_out, void** field_ptr_out);

/**
 * @brief Commit and free an in-place write-back scope opened with plume_data_write_scope_begin (plugin-side API).
 *
 * Finalises the scope (leaving the tracker slot staged for the model flush) and frees the scope handle. The handle
 * must not be used afterwards. Always frees the scope, even if committing reports an error.
 *
 * @param scope Opaque write-scope handle returned by plume_data_write_scope_begin
 * @return Error code
 */
int plume_data_write_scope_commit(void* scope);

/**
 * @brief Free a C string previously returned by a Plume API function (e.g. plume_data_pending_writebacks,
 * plume_manager_active_fields). Use this instead of delete[] directly — required for Fortran callers.
 *
 * @param s String to free (may be null)
 */
void plume_free_string(char* s);

/**
 * @brief Get the names of parameters with pending (unacknowledged) write-backs (model-side API).
 *
 * Returns a comma-separated string of parameter names. The caller is responsible for
 * freeing the returned string with plume_free_string().
 *
 * @param h Handle
 * @param names Output: comma-separated pending parameter names (caller must free with plume_free_string)
 * @return Error code
 */
int plume_data_pending_writebacks(plume_data_handle_t* h, char** names);

/**
 * @brief Acknowledge ingestion of a written parameter (model-side API).
 *
 * @param h Handle
 * @param name Parameter name to acknowledge
 * @return Error code
 */
int plume_data_acknowledge_writeback(plume_data_handle_t* h, const char* name);

/**
 * @brief Whether the plugin owning this data handle may write a param now (plugin-side API).
 *
 * True only within the run of a hook point at which the plugin has been granted write access to the param (and
 * while the write is still permitted by the write-back policy). Lets a plugin bound to several hook points find out
 * whether a param is writable or read-only at the hook point it is being run at.
 *
 * @param h Handle
 * @param name Parameter name
 * @param writable Output: true if the param can be written now
 * @return Error code
 */
int plume_data_is_writable(plume_data_handle_t* h, const char* name, bool* writable);

/**
 * @brief Plugin-facing: is a param in scope at the hook point being run?
 *
 * True only within the run of a hook point at which the plugin negotiated the param: a param required with a hook
 * scope is in scope at the hook points of its scope, a param required without one at every hook point the plugin is
 * bound to. False outside a run (plugin setup and teardown) and for a param the plugin did not negotiate. Lets a
 * plugin bound to several hook points find out which of its params to use in the current run. It does not tell
 * whether the model has refreshed the value, and it does not depend on write-back being in use.
 *
 * @param h Handle
 * @param name Parameter name
 * @param in_scope Output: true if the param is in scope now
 * @return Error code
 */
int plume_data_is_in_scope(plume_data_handle_t* h, const char* name, bool* in_scope);


#if defined(__cplusplus)
}  // extern "C"
#endif
