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
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "eckit/config/YAMLConfiguration.h"
#include "eckit/config/LocalConfiguration.h"
#include "eckit/exception/Exceptions.h"
#include "eckit/filesystem/PathName.h"
#include "eckit/linalg/Tensor.h"
#include "eckit/runtime/Main.h"

#include "atlas/array.h"
#include "atlas/field/Field.h"

#include "plume.h"
#include "plume/Manager.h"
#include "plume/data/ParameterCatalogue.h"
#include "plume/data/ModelData.h"

/* Error handling */

static std::string g_current_error_str;
static plume_failure_handler_t g_failure_handler = nullptr;
static void* g_failure_handler_context           = nullptr;
static bool plume_initialised                    = false;


/** Returns the error string */
const char* plume_error_string(int err) {
    switch (err) {
        case PLUME_SUCCESS:
            return "Success";
        case PLUME_ERROR_GENERAL_EXCEPTION:
        case PLUME_ERROR_UNKNOWN_EXCEPTION:
            return g_current_error_str.c_str();
        default:
            return "<unknown>";
    };
}

int innerWrapFn(std::function<int()> f) {
    return f();
}

int innerWrapFn(std::function<void()> f) {
    f();
    return PLUME_SUCCESS;
}

/** Wraps API functions and properly set errors to be reported
 * to the C interface */
template <typename FN>
int wrapApiFunction(FN f) {

    try {
        return innerWrapFn(f);
    }
    catch (eckit::Exception& e) {
        eckit::Log::error() << "Caught exception on C-C++ API boundary: " << e.what() << std::endl;
        g_current_error_str = e.what();
        if (g_failure_handler) {
            g_failure_handler(g_failure_handler_context, PLUME_ERROR_GENERAL_EXCEPTION);
        }
        return PLUME_ERROR_GENERAL_EXCEPTION;
    }
    catch (std::exception& e) {
        eckit::Log::error() << "Caught exception on C-C++ API boundary: " << e.what() << std::endl;
        g_current_error_str = e.what();
        if (g_failure_handler) {
            g_failure_handler(g_failure_handler_context, PLUME_ERROR_GENERAL_EXCEPTION);
        }
        return PLUME_ERROR_GENERAL_EXCEPTION;
    }
    catch (...) {
        eckit::Log::error() << "Caught unknown on C-C++ API boundary" << std::endl;
        g_current_error_str = "Unrecognised and unknown exception";
        if (g_failure_handler) {
            g_failure_handler(g_failure_handler_context, PLUME_ERROR_UNKNOWN_EXCEPTION);
        }
        return PLUME_ERROR_UNKNOWN_EXCEPTION;
    }

    ASSERT(false);
}

int plume_set_failure_handler(plume_failure_handler_t handler, void* context) {
    return wrapApiFunction([handler, context] {
        g_failure_handler         = handler;
        g_failure_handler_context = context;
        eckit::Log::info() << "plume-plugins setting failure handler fn." << std::endl;
    });
}

// parse a comma-separated list of hook point names, ignoring blanks around names and empty entries
static std::set<std::string> parseHookList(const char* hooks) {
    ASSERT(hooks);
    std::set<std::string> parsed;
    std::stringstream ss{std::string{hooks}};
    std::string token;
    while (std::getline(ss, token, ',')) {
        const auto first = token.find_first_not_of(" \t");
        if (first == std::string::npos) {
            continue;
        }
        const auto last = token.find_last_not_of(" \t");
        parsed.insert(token.substr(first, last - first + 1));
    }
    if (parsed.empty()) {
        throw eckit::BadValue("Hook scope '" + std::string{hooks} + "' contains no hook point name", Here());
    }
    return parsed;
}

// offer a param with an optional hook scope (NULL or "": unscoped) and access mode. Defined outside the
// extern "C" block: a template cannot have C linkage.
template <typename T>
static void offerExt(plume::Protocol& protocol, const char* name, const char* avail, const char* comment,
                     bool writable, const char* hooks) {
    if (hooks == nullptr || std::string{hooks}.empty()) {
        protocol.offer<T>(name, avail, comment, writable);
    }
    else {
        protocol.offerAt<T>(name, avail, comment, parseHookList(hooks), writable);
    }
}

#ifdef __cplusplus
extern "C" {
#endif


// Interface Protocol handle
struct plume_protocol_handle_t {
    plume_protocol_handle_t(plume::Protocol* protocol) : impl_(protocol) {}
    ~plume_protocol_handle_t() noexcept(false) {}
    std::unique_ptr<plume::Protocol> impl_;
};

// Model handle
struct plume_manager_handle_t {
    plume_manager_handle_t(plume::Manager* manager) : impl_(manager) {}
    ~plume_manager_handle_t() noexcept(false) {}
    std::unique_ptr<plume::Manager> impl_;
};

// PLUME data
struct plume_data_handle_t {
    plume_data_handle_t(plume::data::ModelData* run_data) : impl_{run_data} {}
    ~plume_data_handle_t() noexcept(false) {}
    plume::data::ModelData* impl_;

    // May / may not own underlying data
    bool ownsData_;
};


// initialization
int plume_initialise(int argc, char** argv) {
    return wrapApiFunction([argc, argv] {
        eckit::Log::info() << "*** Initialising Plume C-API ***" << std::endl;
        eckit::Main::initialise(argc, argv);

        if (plume_initialised) {
            throw eckit::UnexpectedState("Initialising Plume library twice!", Here());
        }

        if (!plume_initialised) {
            eckit::Main::initialise(1, const_cast<char**>(argv));
            plume_initialised = true;
        }
    });
}

int plume_finalise() {
    return wrapApiFunction([] {
        eckit::Log::info() << "*** Finalising Plume C-API ***" << std::endl;
        if (!plume_initialised) {
            throw eckit::UnexpectedState("Plume library not initialised!", Here());
        }
        else {
            plume_initialised = false;
        }
    });
}
// --------------------------------------------------------------------------------------


// ------------------------------------ PLUME protocol -----------------------------------
int plume_protocol_create_handle(plume_protocol_handle_t** h) {
    return wrapApiFunction([h] {
        *h = new plume_protocol_handle_t(new plume::Protocol);
        ASSERT(*h);
        ASSERT((*h)->impl_);
    });
}

int plume_protocol_offer_int(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<int>(name, avail, comment);
    });
}
int plume_protocol_offer_bool(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<bool>(name, avail, comment);
    });
}
int plume_protocol_offer_float(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<float>(name, avail, comment);
    });
}
int plume_protocol_offer_double(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<double>(name, avail, comment);
    });
}
int plume_protocol_offer_atlas_field(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<atlas::Field>(name, avail, comment);
    });
}

int plume_protocol_offer_int_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks) {
    return wrapApiFunction([h, name, avail, comment, writable, hooks] {
        ASSERT(h);
        ASSERT((h)->impl_);
        offerExt<int>(*h->impl_, name, avail, comment, writable, hooks);
    });
}
int plume_protocol_offer_bool_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks) {
    return wrapApiFunction([h, name, avail, comment, writable, hooks] {
        ASSERT(h);
        ASSERT((h)->impl_);
        offerExt<bool>(*h->impl_, name, avail, comment, writable, hooks);
    });
}
int plume_protocol_offer_float_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks) {
    return wrapApiFunction([h, name, avail, comment, writable, hooks] {
        ASSERT(h);
        ASSERT((h)->impl_);
        offerExt<float>(*h->impl_, name, avail, comment, writable, hooks);
    });
}
int plume_protocol_offer_double_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks) {
    return wrapApiFunction([h, name, avail, comment, writable, hooks] {
        ASSERT(h);
        ASSERT((h)->impl_);
        offerExt<double>(*h->impl_, name, avail, comment, writable, hooks);
    });
}
int plume_protocol_offer_atlas_field_ext(plume_protocol_handle_t* h, const char* name, const char* avail,
                               const char* comment, bool writable, const char* hooks) {
    return wrapApiFunction([h, name, avail, comment, writable, hooks] {
        ASSERT(h);
        ASSERT((h)->impl_);
        offerExt<atlas::Field>(*h->impl_, name, avail, comment, writable, hooks);
    });
}

int plume_protocol_offer_hook(plume_protocol_handle_t* h, const char* name, const char* comment) {
    return wrapApiFunction([h, name, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offerHook(name, comment);
    });
}

int plume_protocol_offer_int_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<int>(name, avail, comment, /*writable=*/true);
    });
}
int plume_protocol_offer_bool_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<bool>(name, avail, comment, /*writable=*/true);
    });
}
int plume_protocol_offer_float_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<float>(name, avail, comment, /*writable=*/true);
    });
}
int plume_protocol_offer_double_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<double>(name, avail, comment, /*writable=*/true);
    });
}
int plume_protocol_offer_atlas_field_writable(plume_protocol_handle_t* h, const char* name, const char* avail, const char* comment) {
    return wrapApiFunction([h, name, avail, comment] {
        ASSERT(h);
        ASSERT((h)->impl_);
        h->impl_->offer<atlas::Field>(name, avail, comment, /*writable=*/true);
    });
}

int plume_protocol_delete_handle(plume_protocol_handle_t* h) {
    return wrapApiFunction([&h] {
        if (h) {
            delete h;
            h = nullptr;
        }
    });
}
// --------------------------------------------------------------------------------------



// ------------------------------------ PLUME manager ----------------------------------------

// Create a plume-plugin manager handle
int plume_manager_create_handle(plume_manager_handle_t** h) {
    return wrapApiFunction([h] {
        *h = new plume_manager_handle_t(new plume::Manager);
        ASSERT(*h);
        ASSERT((*h)->impl_);
    });
}

int plume_manager_configure(plume_manager_handle_t* h, const char* config_path) {
    return wrapApiFunction([h, config_path] {
        ASSERT(h);
        ASSERT((h)->impl_);

        // Manager Configuration
        eckit::YAMLConfiguration mgrConfig{eckit::PathName(config_path)};
        h->impl_->configure(mgrConfig);

    });
}

int plume_manager_configure_from_string(plume_manager_handle_t* h, const char* config_string) {
    return wrapApiFunction([h, config_string] {
        ASSERT(h);
        ASSERT((h)->impl_);

        // Manager Configuration
        eckit::YAMLConfiguration mgrConfig{std::string(config_string)};
        h->impl_->configure(mgrConfig);

    });
}

int plume_manager_negotiate(plume_manager_handle_t* h, plume_protocol_handle_t* p) {
    return wrapApiFunction([h, p] {
        ASSERT(h);
        ASSERT((h)->impl_);

        ASSERT(p);
        ASSERT((p)->impl_);

        h->impl_->negotiate( *(p->impl_) );

    });
}

// feed plugins with data
int plume_manager_feed_plugins(plume_manager_handle_t* h, plume_data_handle_t* fdata) {
    return wrapApiFunction([h, fdata] {
        ASSERT(h);
        ASSERT((h)->impl_);
        ASSERT(fdata);
        ASSERT((fdata)->impl_);

        h->impl_->feedPlugins(*(fdata->impl_));
    });
}

int plume_manager_active_fields(plume_manager_handle_t* h, char** str_in) {

    return wrapApiFunction([h, &str_in] {
        ASSERT(h);
        ASSERT((h)->impl_);
        ASSERT(str_in);
        // Clear output up front so a failure never leaves a stale pointer with the caller.
        *str_in = nullptr;

        // Decide how we want to wrap the data..
        auto req_params = h->impl_->getActiveParams();

        // concatenate param names into a CS-string
        std::string tmp;
        for (const auto& p : req_params) {
            if (!tmp.empty()) {
                tmp += ',';
            }
            tmp += p;
        }

        // allocate and return
        *str_in = strcpy(new char[tmp.length() + 1], tmp.c_str());
    });
}

int plume_manager_active_data_catalogue(plume_manager_handle_t* h, void** active_data_catalogue) {
    return wrapApiFunction([h, &active_data_catalogue] {
        ASSERT(h);
        ASSERT((h)->impl_);
        ASSERT(active_data_catalogue);
        // Clear output up front so a failure never leaves a stale pointer with the caller.
        *active_data_catalogue = nullptr;

        *active_data_catalogue = new eckit::LocalConfiguration(h->impl_->getActiveDataCatalogue().getConfig());
    });
}

int plume_manager_is_param_requested(plume_manager_handle_t* h, const char* name, bool* requested) {
    return wrapApiFunction([h, name, &requested] {
        ASSERT(h);
        ASSERT((h)->impl_);
 
        std::string namestr{name};
        *requested = h->impl_->isParamRequested(namestr);
    });
}

int plume_manager_active_params_at_hook(plume_manager_handle_t* h, const char* hook, bool derived, char** str_in) {

    return wrapApiFunction([h, hook, derived, &str_in] {
        ASSERT(h);
        ASSERT((h)->impl_);

        auto req_params = h->impl_->getActiveParamsAtHook(hook, derived);

        // concatenate param names into a CS-string
        std::string tmp;
        for (const auto& p : req_params) {
            if (!tmp.empty()) {
                tmp += ',';
            }
            tmp += p;
        }

        // allocate and return
        *str_in = strcpy(new char[tmp.length() + 1], tmp.c_str());
    });
}

int plume_manager_is_param_requested_at_hook(plume_manager_handle_t* h, const char* name, const char* hook,
                                             bool* requested) {
    return wrapApiFunction([h, name, hook, &requested] {
        ASSERT(h);
        ASSERT((h)->impl_);

        *requested = h->impl_->isParamRequestedAtHook(std::string{name}, std::string{hook});
    });
}

int plume_manager_is_hook_active(plume_manager_handle_t* h, const char* name, bool* active) {
    return wrapApiFunction([h, name, &active] {
        ASSERT(h);
        ASSERT((h)->impl_);

        *active = h->impl_->isHookActive(std::string{name});
    });
}

int plume_manager_writable_params_at_hook(plume_manager_handle_t* h, const char* hook, char** names) {
    return wrapApiFunction([h, hook, &names] {
        ASSERT(h);
        ASSERT((h)->impl_);
        ASSERT(names);
        // Clear output up front so a failure never leaves a stale pointer with the caller.
        *names = nullptr;
        std::string tmp;
        for (const auto& p : h->impl_->getWritableParamsAtHook(hook)) {
            if (!tmp.empty()) {
                tmp += ',';
            }
            tmp += p;
        }
        *names = strcpy(new char[tmp.length() + 1], tmp.c_str());
    });
}

int plume_manager_registered_hooks(plume_manager_handle_t* h, char** str_in) {

    return wrapApiFunction([h, &str_in] {
        ASSERT(h);
        ASSERT((h)->impl_);

        auto hooks = h->impl_->registeredHooks();

        // concatenate hook point names into a CS-string
        std::string tmp;
        for (const auto& hook : hooks) {
            if (!tmp.empty()) {
                tmp += ',';
            }
            tmp += hook;
        }

        // allocate and return
        *str_in = strcpy(new char[tmp.length() + 1], tmp.c_str());
    });
}

int plume_manager_is_plugin_activated(plume_manager_handle_t* h, const char* name, bool* activated) {
    return wrapApiFunction([h, name, &activated] {
        ASSERT(h);
        ASSERT((h)->impl_);

        std::string namestr{name};
        *activated = h->impl_->isPluginActivated(namestr);
    });
}

int plume_manager_run(plume_manager_handle_t* h) {
    return wrapApiFunction([h] {
        ASSERT(h);
        ASSERT((h)->impl_);

        h->impl_->run();
    });
}

int plume_manager_run_hook(plume_manager_handle_t* h, const char* hook) {
    return wrapApiFunction([h, hook] {
        ASSERT(h);
        ASSERT((h)->impl_);

        h->impl_->run(std::string{hook});
    });
}

int plume_manager_teardown(plume_manager_handle_t* h) {
    return wrapApiFunction([h] {
        ASSERT(h);
        ASSERT((h)->impl_);

        h->impl_->teardown();
    });    
}

int plume_manager_delete_handle(plume_manager_handle_t* h) {
    return wrapApiFunction([&h] {
        if (h) {
            delete h;
            h = nullptr;
        }
    });
}
// --------------------------------------------------------------------------------------

// ------------------------------------ PLUME data ----------------------------------------
int plume_data_create_handle_t(plume_data_handle_t** h) {
    return wrapApiFunction([h] {
        *h = new plume_data_handle_t(new plume::data::ModelData);
        ASSERT(*h);
        ASSERT((*h)->impl_);
        (*h)->ownsData_ = true;
    });
}

int plume_data_create_handle_from_ptr(plume_data_handle_t** h, void* cptr) {
    return wrapApiFunction([h, cptr] {
        *h = new plume_data_handle_t(static_cast<plume::data::ModelData*>(cptr));
        ASSERT(*h);
        ASSERT((*h)->impl_);
        (*h)->ownsData_ = false;
    });
}

int plume_data_delete_handle(plume_data_handle_t* h) {
    return wrapApiFunction([&h] {
        if (h) {

            // delete data if owned
            if (h->ownsData_) {
                delete h->impl_;
                h->impl_ = nullptr;
            }

            // delete handle
            delete h;
            h = nullptr;
        }
    });
}



// ------------------ Data creators ------------------
// insert int param into the data structure
int plume_data_create_int(plume_data_handle_t* h, const char* name, int param) {
    return wrapApiFunction([h, name, param] {
        h->impl_->createParam(name, param);
    });
}

// insert int param into the data structure
int plume_data_create_bool(plume_data_handle_t* h, const char* name, bool param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->createParam(name, param); 
    });
}

// insert double param into the data structure
int plume_data_create_float(plume_data_handle_t* h, const char* name, float param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->createParam(name, param); 
    });
}

// insert double param into the data structure
int plume_data_create_double(plume_data_handle_t* h, const char* name, double param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->createParam(name, param); 
    });
}


// ------------------ Data updaters ------------------
// insert int param into the data structure
int plume_data_update_int(plume_data_handle_t* h, const char* name, int param) {
    return wrapApiFunction([h, name, param] {
        h->impl_->updateParam(name, param);
    });
}

// insert int param into the data structure
int plume_data_update_bool(plume_data_handle_t* h, const char* name, bool param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->updateParam(name, param); 
    });
}

// insert double param into the data structure
int plume_data_update_float(plume_data_handle_t* h, const char* name, float param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->updateParam(name, param); 
    });
}

// insert double param into the data structure
int plume_data_update_double(plume_data_handle_t* h, const char* name, double param) {
    return wrapApiFunction([h, name, param] { 
        h->impl_->updateParam(name, param); 
    });
}



// ------------------ Data providers ------------------
// insert int param into the data structure
int plume_data_provide_int(plume_data_handle_t* h, const char* name, int* param) {
    return wrapApiFunction([h, name, param] {
        h->impl_->provideParam(name, param);
    });
}

// insert int param into the data structure
int plume_data_provide_bool(plume_data_handle_t* h, const char* name, bool* param) {
    return wrapApiFunction([h, name, param] { h->impl_->provideParam(name, param); });
}

// insert double param into the data structure
int plume_data_provide_float(plume_data_handle_t* h, const char* name, float* param) {
    return wrapApiFunction([h, name, param] { h->impl_->provideParam(name, param); });
}

// insert double param into the data structure
int plume_data_provide_double(plume_data_handle_t* h, const char* name, double* param) {
    return wrapApiFunction([h, name, param] { h->impl_->provideParam(name, param); });
}

// -------- Atlas objects
int plume_data_provide_atlas_field_shared(plume_data_handle_t* h, const char* name, void* ptr) {
    return wrapApiFunction([h, name, ptr] {
        // The Fortran/C boundary yields the model field's Implementation pointer; wrap it in an atlas::Field
        // handle. provideParam copies this handle into the parameter (non-owning: the data stays model-owned),
        // so this local wrapper may safely be destroyed on return.
        atlas::Field field(static_cast<atlas::Field::Implementation*>(ptr));
        h->impl_->provideParam(name, &field);
    });
}


// ----------------- Data view "updaters" (Plugin API) -----------------
//
// NOTE (PLUME-75): the read-only field guarantee is C++-ONLY. On the C++ side, a plugin holding a
// data::ModelDataView gets getParam<atlas::Field> back as a read-only data::FieldView (no mutable handle escapes).
// This C entry point, however, wraps a full data::ModelData* and hands the raw FieldImpl pointer straight to the
// Fortran atlas_field below, so a Fortran plugin still receives a fully mutable field that shares the model's buffer
// and can bypass the write-back tracker. Extending the FieldView-style enforcement to the Fortran/C path is a
// possible follow-up (needs a read-only Fortran field wrapper or a copy-returning entry point).
int plume_data_get_shared_atlas_field(plume_data_handle_t* h, const char* name, void** ptr) {
    return wrapApiFunction([h, name, ptr] {
        ASSERT(ptr);
        // Clear output up front so a failure never leaves a stale pointer with the caller.
        *ptr = nullptr;
        *ptr = h->impl_->getParam<atlas::Field>(name).get();
    });
}

int plume_data_get_int(plume_data_handle_t* h, const char* name, int* val) {
    return wrapApiFunction([h, name, val] { *val = h->impl_->getParam<int>(name); });
}

int plume_data_get_bool(plume_data_handle_t* h, const char* name, bool* val) {
    return wrapApiFunction([h, name, val] { *val = h->impl_->getParam<bool>(name); });
}

int plume_data_get_float(plume_data_handle_t* h, const char* name, float* val) {
    return wrapApiFunction([h, name, val] { *val = h->impl_->getParam<float>(name); });
}

int plume_data_get_double(plume_data_handle_t* h, const char* name, double* val) {
    return wrapApiFunction([h, name, val] { *val = h->impl_->getParam<double>(name); });
}

int plume_data_print(plume_data_handle_t* h) {
    return wrapApiFunction([h] { h->impl_->print(); });
}

int plume_data_set_updated(plume_data_handle_t* h, const int count, const char** names) {
    std::vector<std::string> params;
    for (int i = 0; i < count; ++i) {
        params.push_back(names[i]);
    }
    return wrapApiFunction([h, params] {h->impl_->setUpdated(params); });
}


// ----------------- Write-back API -----------------

int plume_data_write_int(plume_data_handle_t* h, const char* name, int val) {
    return wrapApiFunction([h, name, val] {
        ASSERT(h);
        ASSERT(h->impl_);
        h->impl_->writeParam<int>(name, val);
    });
}

int plume_data_write_bool(plume_data_handle_t* h, const char* name, bool val) {
    return wrapApiFunction([h, name, val] {
        ASSERT(h);
        ASSERT(h->impl_);
        h->impl_->writeParam<bool>(name, val);
    });
}

int plume_data_write_float(plume_data_handle_t* h, const char* name, float val) {
    return wrapApiFunction([h, name, val] {
        ASSERT(h);
        ASSERT(h->impl_);
        h->impl_->writeParam<float>(name, val);
    });
}

int plume_data_write_double(plume_data_handle_t* h, const char* name, double val) {
    return wrapApiFunction([h, name, val] {
        ASSERT(h);
        ASSERT(h->impl_);
        h->impl_->writeParam<double>(name, val);
    });
}

int plume_data_write_atlas_field(plume_data_handle_t* h, const char* name, void* ptr) {
    return wrapApiFunction([h, name, ptr] {
        ASSERT(h);
        ASSERT(h->impl_);
        auto field_ptr = static_cast<atlas::Field::Implementation*>(ptr);
        h->impl_->writeParam<atlas::Field>(name, atlas::Field(field_ptr));
    });
}

// C-side backing for the Fortran plume_write_scope. Buffer fetched as in plume_data_get_shared_atlas_field:
// h->impl_ is statically a ModelData* and getParam is non-virtual, so it binds to the mutable ModelData::getParam.
int plume_data_write_scope_begin(plume_data_handle_t* h, const char* name, void** scope_out, void** field_ptr_out) {
    return wrapApiFunction([h, name, scope_out, field_ptr_out] {
        ASSERT(h);
        ASSERT(h->impl_);
        ASSERT(scope_out);
        ASSERT(field_ptr_out);
        // Clear outputs up front so a failed staging never leaves stale pointers with the caller.
        *scope_out     = nullptr;
        *field_ptr_out = nullptr;
        // Stage first: throws cleanly (nothing allocated) if unauthorised/policy-violating.
        auto scope     = std::make_unique<plume::data::WriteScope>(h->impl_->writeParam(name));
        *field_ptr_out = h->impl_->getParam<atlas::Field>(name).get();
        *scope_out     = scope.release();
    });
}

int plume_data_write_scope_commit(void* scope) {
    return wrapApiFunction([scope] {
        ASSERT(scope);
        // Adopt ownership so the WriteScope is always freed, even if commit() throws.
        std::unique_ptr<plume::data::WriteScope> s(static_cast<plume::data::WriteScope*>(scope));
        s->commit();
    });
}

int plume_data_pending_writebacks(plume_data_handle_t* h, char** names) {
    return wrapApiFunction([h, &names] {
        ASSERT(h);
        ASSERT(h->impl_);
        ASSERT(names);
        // Clear output up front so a failure never leaves a stale pointer with the caller.
        *names = nullptr;
        auto pending = h->impl_->pendingWritebacks();
        std::string tmp;
        for (const auto& p : pending) {
            if (!tmp.empty()) {
                tmp += ',';
            }
            tmp += p;
        }
        *names = strcpy(new char[tmp.length() + 1], tmp.c_str());
    });
}

int plume_data_acknowledge_writeback(plume_data_handle_t* h, const char* name) {
    return wrapApiFunction([h, name] {
        ASSERT(h);
        ASSERT(h->impl_);
        h->impl_->acknowledgeWriteback(name);
    });
}
int plume_data_is_writable(plume_data_handle_t* h, const char* name, bool* writable) {
    return wrapApiFunction([h, name, writable] {
        ASSERT(h);
        ASSERT(h->impl_);
        ASSERT(writable);
        *writable = h->impl_->isWritable(name);
    });
}
int plume_data_is_in_scope(plume_data_handle_t* h, const char* name, bool* in_scope) {
    return wrapApiFunction([h, name, in_scope] {
        ASSERT(h);
        ASSERT(h->impl_);
        ASSERT(name);
        ASSERT(in_scope);
        *in_scope = h->impl_->isInScope(name);
    });
}

void plume_free_string(char* s) {
    delete[] s;
}

// --------------------------------------------------------------------------------------


#ifdef __cplusplus
}
#endif
