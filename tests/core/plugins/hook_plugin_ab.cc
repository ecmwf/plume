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
#include "hook_plugin.h"

#include "eckit/log/Log.h"


namespace plume_hook_plugin {

REGISTER_LIBRARY(HookPluginAB)

HookPluginAB::HookPluginAB() : Plugin("HookPluginAB"){};

const HookPluginAB& HookPluginAB::instance() {
    static HookPluginAB instance;
    return instance;
}
//--------------------------------------------------------------


static plume::PluginCoreBuilder<HookPluginCoreAB> hook_plugincore_AB_Builder_;

HookPluginCoreAB::HookPluginCoreAB(const eckit::Configuration& conf) : PluginCore(conf) {}

// nothing is in scope outside a run
void HookPluginCoreAB::setup() {
    ASSERT(!modelData().isInScope("I"));
}

void HookPluginCoreAB::teardown() {
    ASSERT(!modelData().isInScope("I"));
}

void HookPluginCoreAB::run() {
    eckit::Log::info() << "HookPluginCoreAB running" << std::endl;

    // This plugin is bound to two hook points, and it is not told which one it is being run at. It has one
    // counter per hook point: bumpCounter() only touches the one that is writable at the hook point being run
    // (the test requests each of them writable at one hook point only).
    bumpCounter(modelData(), "count-AB-hook-A");
    bumpCounter(modelData(), "count-AB-hook-B");

    // In-scope probes: when the test requests them (through the manager configuration), the plugin counts in
    // "seen-<probe>" the runs during which <probe> is in scope. "I" is required without a hook scope, the test
    // requests "J" and "count-D" at one hook point each.
    for (const std::string probe : {"I", "J", "count-D"}) {

        const std::string seen = "seen-" + probe;
        if (!modelData().hasParameter(probe) || !modelData().hasParameter(seen)) {
            continue;
        }

        // reading a param is permitted whether or not it is in scope
        modelData().getParam<int>(probe);

        if (modelData().isInScope(probe)) {
            bumpCounter(modelData(), seen);
        }
    }
}

}  // namespace plume_hook_plugin
