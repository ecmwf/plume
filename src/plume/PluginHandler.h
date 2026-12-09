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

#include <map>
#include <memory>
#include <set>
#include <string>

#include "plume/Hook.h"
#include "plume/Plugin.h"
#include "plume/PluginConfig.h"
#include "plume/PluginCore.h"
#include "plume/PluginDecision.h"


namespace plume {

/**
 * @brief Handles a Plugin (and its association to a PluginCore)
 * 
 */
class PluginHandler {

public:

    PluginHandler(Plugin& plugin, const PluginConfig& config, const PluginDecision& decision);

    ~PluginHandler() = default;

    // Delete the copy constructor and assignment operator
    PluginHandler(const PluginHandler&) = delete;
    PluginHandler& operator=(const PluginHandler&) = delete;

    // Default move constructor and assignment operator
    PluginHandler(PluginHandler&& other) = default;
    PluginHandler& operator=(PluginHandler&& other) = default;

    /**
     * @brief is Active
     * 
     * @return true 
     * @return false 
     */
    bool isActive() const ;

    /** Activate this plugin (associating it to a plugincore)
     * @brief 
     * 
     * @param plugincorePtr 
     */
    void activate(std::unique_ptr<PluginCore> plugincorePtr);

    /**
     * @brief Get the Active Param Names
     * 
     * @return std::set<std::string> 
     */
    const std::set<std::string> getRequiredParamNames(bool derived = true) const;

    /**
     * @brief Get the Active Params
     * 
     * @return std::set<plume::data::ParameterDefinition> 
     */
    const std::set<plume::data::ParameterDefinition>& getRequiredParams() const;

    /**
     * @brief Forward data to the plugincore
     * 
     * @param data 
     */
    void grabData(data::ModelDataView data);

    /**
     * @brief setup the plugincore
     * 
     */
    void setup();

    /**
     * @brief run the plugincore at the default hook point
     *
     */
    void run();

    /**
     * @brief run the plugincore at a specific hook point
     *
     * The plugincore is not told the name of the hook point: it is run with the parameters that the plugin
     * negotiated at that hook point in scope (see PluginCore::runScoped and ModelDataView::isInScope).
     */
    void run(const std::string& hook);

    /**
     * @brief teardown the plugincore
     *
     */
    void teardown();

    /**
     * @brief Get the Plugin name
     * @return std::string
     */
    std::string pluginName() const;

private:

    // internal Plugin ref
    Plugin& pluginRef_;

    // store the plugin configuration
    PluginConfig config_;

    // internal PluginCore ptr
    std::unique_ptr<PluginCore> plugincorePtr_;

    // offered parameters
    PluginDecision decision_;

    // hook point -> names of the params that the plugin negotiated at that hook point (its params "in scope"
    // there). Resolved once from the decision; the union over the hook points is getRequiredParamNames(), i.e.
    // the content of the plugin-facing data view.
    std::map<std::string, std::set<std::string>> scopeAtHook_;
};

}  // namespace plume