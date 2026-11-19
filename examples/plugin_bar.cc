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
#include "plugin_bar.h"
#include <iostream>


namespace plugin_bar {

REGISTER_LIBRARY(PluginBar)

PluginBar::PluginBar() : Plugin("PluginBar"){};

const PluginBar& PluginBar::instance() {
    static PluginBar instance;
    return instance;
}
//--------------------------------------------------------------


// PluginCoreBar
static plume::PluginCoreBuilder<PluginCoreBar> runnable_plugincore_BarBuilder_;

PluginCoreBar::PluginCoreBar(const eckit::Configuration& conf) : PluginCore(conf) {}

void PluginCoreBar::run() {
    // A plugin is not told which hook point it is being run at. A plugin bound to several hook points
    // (see plume_config_hooks_params.yml) asks instead which of its parameters are in scope, i.e. which
    // ones it requested at the hook point being run.
    for (const std::string name : {"config-param-1", "config-param-2", "config-param-3"}) {
        if (modelData().hasParameter(name)) {
            eckit::Log::info() << "Plugin Bar: parameter " << name << " is "
                               << (modelData().isInScope(name) ? "in scope" : "not in scope") << std::endl;
        }
    }

    eckit::Log::info() << "Plugin Bar running..." << std::endl;

    eckit::Log::info() << " ---> data contains parameters: " << std::endl;
    modelData().print();


    // list all available parameters of type "atlas_field"
    eckit::Log::info() << " ---> data contains parameters of type 'atlas_field': " << std::endl;
    for (const auto& key : modelData().listAvailableParameters("ATLAS_FIELD")) {
        eckit::Log::info() << "Param: " << key << std::endl;
    }


    eckit::Log::info() << "Plugin Bar consuming parameters: (" 
                       << "K=" << modelData().getParam<int>("K") << ", "
                       << "field=" << modelData().getParam<atlas::Field>("field_dummy_1") << ") "
                       << std::endl;
}

//--------------------------------------------------------------


}  // namespace plugin_bar
