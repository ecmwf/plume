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
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

#include "eckit/config/YAMLConfiguration.h"
#include "eckit/exception/Exceptions.h"
#include "eckit/testing/Test.h"

#include "ManagerTestAccess.h"
#include "plume/Hook.h"
#include "plume/Manager.h"
#include "plume/data/ModelData.h"


using namespace eckit::testing;

namespace plume::test {

namespace {

// Three plugins:
//  - HookPluginA       bound to "hook-A"
//  - HookPluginAB      bound to "hook-A" and "hook-B"
//  - HookPluginDefault declares no hook point, so it is bound to the default one
const std::string managerConfig = R"YAML(
plugins:
  - lib: hook_plugins
    name: HookPluginA
    core-config: {}
  - lib: hook_plugins
    name: HookPluginAB
    core-config: {}
  - lib: hook_plugins
    name: HookPluginDefault
    core-config: {}
)YAML";


// As managerConfig, with the counters requested writable so that the plugincores can bump them
// (per-hook access for HookPluginAB: each of its counters is writable at one hook point only)
const std::string dispatchConfig = R"YAML(
write-back-policy: single-writer
plugins:
  - lib: hook_plugins
    name: HookPluginA
    parameters:
      -
        - name: count-A
          type: INT
          writable: true
    core-config: {}
  - lib: hook_plugins
    name: HookPluginAB
    parameters:
      -
        - name: count-AB-hook-A
          type: INT
          writable: [hook-A]
        - name: count-AB-hook-B
          type: INT
          writable: [hook-B]
    core-config: {}
  - lib: hook_plugins
    name: HookPluginDefault
    parameters:
      -
        - name: count-D
          type: INT
          writable: true
    core-config: {}
)YAML";


// In-scope probes for HookPluginAB, which is bound to both hook points: "J" is requested at hook-A only and
// "count-D" at hook-B only (both read-only), while "I" is required by the plugin without a hook scope. The
// plugincore counts in "seen-<probe>" (writable at both hook points) the runs during which <probe> is in scope.
// HookPluginA, bound to hook-A as well, negotiates neither "J" nor "count-D".
const std::string inScopeConfig = R"YAML(
write-back-policy: single-writer
plugins:
  - lib: hook_plugins
    name: HookPluginA
    core-config: {}
  - lib: hook_plugins
    name: HookPluginAB
    parameters:
      -
        - name: J
          type: INT
          hooks: [hook-A]
        - name: count-D
          type: INT
          hooks: [hook-B]
        - name: seen-I
          type: INT
          writable: true
        - name: seen-J
          type: INT
          writable: true
        - name: seen-count-D
          type: INT
          writable: true
    core-config: {}
)YAML";


// acknowledge the write-backs of the last run, as a model would after ingesting them
void acknowledgeAll(plume::data::ModelData& data) {
    for (const auto& name : data.pendingWritebacks()) {
        data.acknowledgeWriteback(name);
    }
}


plume::Protocol makeOffers() {
    plume::Protocol offers;
    offers.offer<int>("I", "always", "param I");
    offers.offer<int>("J", "always", "param J");
    // the counters are offered writable: plugins may bump them where they are granted write access
    offers.offer<int>("count-A", "always", "counter for HookPluginA", /*writable=*/true);
    offers.offer<int>("count-AB-hook-A", "always", "counter for HookPluginAB at hook-A", /*writable=*/true);
    offers.offer<int>("count-AB-hook-B", "always", "counter for HookPluginAB at hook-B", /*writable=*/true);
    offers.offer<int>("count-D", "always", "counter for HookPluginDefault", /*writable=*/true);
    // counters of the runs during which a param was in scope for HookPluginAB
    offers.offer<int>("seen-I", "always", "runs of HookPluginAB with I in scope", /*writable=*/true);
    offers.offer<int>("seen-J", "always", "runs of HookPluginAB with J in scope", /*writable=*/true);
    offers.offer<int>("seen-count-D", "always", "runs of HookPluginAB with count-D in scope", /*writable=*/true);

    offers.offerHook("hook-A", "the first hook point");
    offers.offerHook("hook-B", "the second hook point");
    return offers;
}


// model-owned data: it has to outlive Plume, hence the namespace scope
int param_i = 1;
int param_j = 2;


void feedCounters(plume::data::ModelData& data) {
    data.provideParam("I", &param_i);
    data.provideParam("J", &param_j);

    // Plume-owned counters: the plugincores and this test share the same underlying values
    data.createParam("count-A", 0);
    data.createParam("count-AB-hook-A", 0);
    data.createParam("count-AB-hook-B", 0);
    data.createParam("count-D", 0);
    data.createParam("seen-I", 0);
    data.createParam("seen-J", 0);
    data.createParam("seen-count-D", 0);
}

}  // namespace


CASE("test_hook_dispatch") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    // before any negotiation, only the default hook point is registered and running it is a no-op
    EXPECT(plume::Manager::registeredHooks().count(plume::DEFAULT_HOOK) == 1);
    EXPECT_NO_THROW(plume::Manager::run());

    eckit::YAMLConfiguration mgr_cfg(dispatchConfig);
    plume::Manager::configure(mgr_cfg);
    EXPECT(plume::Manager::isConfigured());

    plume::Manager::negotiate(makeOffers());

    // all three plugins are accepted
    EXPECT(plume::Manager::isPluginActivated("HookPluginA"));
    EXPECT(plume::Manager::isPluginActivated("HookPluginAB"));
    EXPECT(plume::Manager::isPluginActivated("HookPluginDefault"));

    // registered hook points: the two offered ones plus the implicit default
    std::set<std::string> expectedHooks = {plume::DEFAULT_HOOK, "hook-A", "hook-B"};
    EXPECT_EQUAL(plume::Manager::registeredHooks(), expectedHooks);

    // all three hook points have something bound to them
    EXPECT(plume::Manager::isHookActive("hook-A"));
    EXPECT(plume::Manager::isHookActive("hook-B"));
    EXPECT(plume::Manager::isHookActive(plume::DEFAULT_HOOK));

    plume::data::ModelData data;
    feedCounters(data);
    plume::Manager::feedPlugins(data);

    // each counter may be written back at the hook point of its plugin only
    EXPECT_EQUAL(plume::Manager::getWritableParamsAtHook("hook-A"),
                 (std::set<std::string>{"count-A", "count-AB-hook-A"}));
    EXPECT_EQUAL(plume::Manager::getWritableParamsAtHook("hook-B"), std::set<std::string>{"count-AB-hook-B"});
    EXPECT_EQUAL(plume::Manager::getWritableParamsAtHook(plume::DEFAULT_HOOK), std::set<std::string>{"count-D"});

    // --- run "hook-A": HookPluginA and HookPluginAB only
    plume::Manager::run("hook-A");
    EXPECT_EQUAL(data.getParam<int>("count-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-B"), 0);
    EXPECT_EQUAL(data.getParam<int>("count-D"), 0);

    // the model is told what was written back during that cycle
    std::vector<std::string> pendingA = data.pendingWritebacks();
    EXPECT_EQUAL(std::set<std::string>(pendingA.begin(), pendingA.end()),
                 (std::set<std::string>{"count-A", "count-AB-hook-A"}));
    acknowledgeAll(data);

    // --- run "hook-B": HookPluginAB only, which now bumps its other counter
    plume::Manager::run("hook-B");
    EXPECT_EQUAL(data.getParam<int>("count-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-B"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-D"), 0);
    acknowledgeAll(data);

    // --- run the default hook point: the plugin that declared no hook point only
    plume::Manager::run();
    EXPECT_EQUAL(data.getParam<int>("count-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-A"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-B"), 1);
    EXPECT_EQUAL(data.getParam<int>("count-D"), 1);
    acknowledgeAll(data);

    // --- a second "hook-A" cycle: the acknowledged slots are re-opened
    plume::Manager::run("hook-A");
    EXPECT_EQUAL(data.getParam<int>("count-A"), 2);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-A"), 2);
    EXPECT_EQUAL(data.getParam<int>("count-AB-hook-B"), 1);

    // ... and re-running it before acknowledging its write-backs is an error
    EXPECT_THROWS(plume::Manager::run("hook-A"));
    acknowledgeAll(data);

    // --- an unregistered hook point is an error, not a silent no-op
    EXPECT_THROWS(plume::Manager::run("not-a-hook"));
    EXPECT_THROWS(plume::Manager::isHookActive("not-a-hook"));

    plume::Manager::teardown();
}


CASE("test_params_in_scope") {

    ManagerTestAccess::reset();

    eckit::YAMLConfiguration mgr_cfg(inScopeConfig);
    plume::Manager::configure(mgr_cfg);
    plume::Manager::negotiate(makeOffers());

    EXPECT(plume::Manager::isPluginActivated("HookPluginA"));
    EXPECT(plume::Manager::isPluginActivated("HookPluginAB"));

    // what the plugins find in scope is what the model is told to keep up to date at each hook point
    EXPECT(plume::Manager::isParamRequestedAtHook("J", "hook-A"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("J", "hook-B"));
    EXPECT(plume::Manager::isParamRequestedAtHook("count-D", "hook-B"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("count-D", "hook-A"));
    EXPECT(plume::Manager::isParamRequestedAtHook("I", "hook-A"));
    EXPECT(plume::Manager::isParamRequestedAtHook("I", "hook-B"));

    // feeding the plugins sets them up: HookPluginCoreAB::setup() asserts that nothing is in scope yet
    plume::data::ModelData data;
    feedCounters(data);
    EXPECT_NO_THROW(plume::Manager::feedPlugins(data));
    EXPECT_EQUAL(data.getParam<int>("seen-I"), 0);
    EXPECT_EQUAL(data.getParam<int>("seen-J"), 0);
    EXPECT_EQUAL(data.getParam<int>("seen-count-D"), 0);

    // --- run "hook-A": "J" is in scope for HookPluginAB, "count-D" is not; "I" (no hook scope) is.
    // HookPluginCoreA::run() asserts that "J" is not in scope for it, although HookPluginAB negotiated it here.
    EXPECT_NO_THROW(plume::Manager::run("hook-A"));
    EXPECT_EQUAL(data.getParam<int>("seen-I"), 1);
    EXPECT_EQUAL(data.getParam<int>("seen-J"), 1);
    EXPECT_EQUAL(data.getParam<int>("seen-count-D"), 0);
    acknowledgeAll(data);

    // --- run "hook-B": the other way round, and "I" is in scope again
    EXPECT_NO_THROW(plume::Manager::run("hook-B"));
    EXPECT_EQUAL(data.getParam<int>("seen-I"), 2);
    EXPECT_EQUAL(data.getParam<int>("seen-J"), 1);
    EXPECT_EQUAL(data.getParam<int>("seen-count-D"), 1);
    acknowledgeAll(data);

    // --- back to "hook-A": the scope follows every invocation
    EXPECT_NO_THROW(plume::Manager::run("hook-A"));
    EXPECT_EQUAL(data.getParam<int>("seen-I"), 3);
    EXPECT_EQUAL(data.getParam<int>("seen-J"), 2);
    EXPECT_EQUAL(data.getParam<int>("seen-count-D"), 1);
    acknowledgeAll(data);

    // HookPluginCoreAB::teardown() asserts that nothing is in scope any more
    EXPECT_NO_THROW(plume::Manager::teardown());
}


CASE("test_params_per_hook") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    eckit::YAMLConfiguration mgr_cfg(managerConfig);
    plume::Manager::configure(mgr_cfg);
    plume::Manager::negotiate(makeOffers());

    // params of the plugins bound to "hook-A": HookPluginA and HookPluginAB
    std::unordered_set<std::string> paramsAtA = plume::Manager::getActiveParamsAtHook("hook-A");
    std::set<std::string> expectedAtA        = {"I", "count-A", "count-AB-hook-A", "count-AB-hook-B"};
    EXPECT_EQUAL(std::set<std::string>(paramsAtA.begin(), paramsAtA.end()), expectedAtA);

    // params of the plugins bound to "hook-B": HookPluginAB only. A plugin bound to several hook
    // points contributes the same params to each of them.
    std::unordered_set<std::string> paramsAtB = plume::Manager::getActiveParamsAtHook("hook-B");
    std::set<std::string> expectedAtB        = {"I", "count-AB-hook-A", "count-AB-hook-B"};
    EXPECT_EQUAL(std::set<std::string>(paramsAtB.begin(), paramsAtB.end()), expectedAtB);

    // params of the plugin bound to the default hook point
    std::unordered_set<std::string> paramsAtDefault = plume::Manager::getActiveParamsAtHook(plume::DEFAULT_HOOK);
    std::set<std::string> expectedAtDefault        = {"J", "count-D"};
    EXPECT_EQUAL(std::set<std::string>(paramsAtDefault.begin(), paramsAtDefault.end()), expectedAtDefault);

    // the per-hook queries discriminate
    EXPECT(plume::Manager::isParamRequestedAtHook("count-A", "hook-A"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("count-A", "hook-B"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("J", "hook-A"));
    EXPECT(plume::Manager::isParamRequestedAtHook("J", plume::DEFAULT_HOOK));

    // the union of the per-hook sets is the global set
    std::set<std::string> unionOfHooks;
    for (const auto& hook : plume::Manager::registeredHooks()) {
        auto params = plume::Manager::getActiveParamsAtHook(hook);
        unionOfHooks.insert(params.begin(), params.end());
    }
    auto globalParams = plume::Manager::getActiveParams();
    EXPECT_EQUAL(unionOfHooks, std::set<std::string>(globalParams.begin(), globalParams.end()));

    // querying an unregistered hook point is an error
    EXPECT_THROWS(plume::Manager::getActiveParamsAtHook("not-a-hook"));
    EXPECT_THROWS(plume::Manager::isParamRequestedAtHook("I", "not-a-hook"));

    // none of these params is derived, so asking for the model-provided ones only changes nothing
    std::unordered_set<std::string> sourceAtA = plume::Manager::getActiveParamsAtHook("hook-A", false);
    EXPECT_EQUAL(std::set<std::string>(sourceAtA.begin(), sourceAtA.end()), expectedAtA);
}


CASE("test_hook_config_override") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    // the configuration re-targets HookPluginA, which declares "hook-A", onto "hook-B"
    std::string mgr_conf_str = R"YAML(
    plugins:
      - lib: hook_plugins
        name: HookPluginA
        hooks: [hook-B]
        core-config: {}
    )YAML";

    eckit::YAMLConfiguration mgr_cfg(mgr_conf_str);
    plume::Manager::configure(mgr_cfg);
    plume::Manager::negotiate(makeOffers());

    EXPECT(plume::Manager::isPluginActivated("HookPluginA"));

    // the configured hook point replaces the declared one
    EXPECT_NOT(plume::Manager::isHookActive("hook-A"));
    EXPECT(plume::Manager::isHookActive("hook-B"));
    EXPECT_NOT(plume::Manager::isHookActive(plume::DEFAULT_HOOK));

    EXPECT(plume::Manager::isParamRequestedAtHook("count-A", "hook-B"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("count-A", "hook-A"));
}


CASE("test_plugin_rejected_when_hook_not_offered") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    std::string mgr_conf_str = R"YAML(
    plugins:
      - lib: hook_plugins
        name: HookPluginAB
        core-config: {}
    )YAML";

    eckit::YAMLConfiguration mgr_cfg(mgr_conf_str);
    plume::Manager::configure(mgr_cfg);

    // HookPluginAB requires both "hook-A" and "hook-B", but only "hook-A" is offered: hook
    // requirements are all-or-nothing, so the plugin must be rejected
    plume::Protocol offers;
    offers.offer<int>("I", "always", "param I");
    offers.offer<int>("count-AB-hook-A", "always", "counter");
    offers.offer<int>("count-AB-hook-B", "always", "counter");
    offers.offerHook("hook-A", "only one of the two required hook points");

    plume::Manager::negotiate(offers);

    EXPECT_NOT(plume::Manager::isPluginActivated("HookPluginAB"));
    EXPECT_NOT(plume::Manager::isHookActive("hook-A"));
}


CASE("test_hook_scoped_params") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    // HookPluginAB is bound to "hook-A" and "hook-B"; through its configuration it additionally
    // requires "J", but only at "hook-B" (hook scope)
    std::string mgr_conf_str = R"YAML(
    plugins:
      - lib: hook_plugins
        name: HookPluginAB
        core-config: {}
        parameters:
          -
            - name: J
              type: INT
              hooks: [hook-B]
    )YAML";

    eckit::YAMLConfiguration mgr_cfg(mgr_conf_str);
    plume::Manager::configure(mgr_cfg);
    plume::Manager::negotiate(makeOffers());

    EXPECT(plume::Manager::isPluginActivated("HookPluginAB"));

    // "J" only counts at "hook-B"; the unscoped params count at both hook points
    std::unordered_set<std::string> paramsAtA = plume::Manager::getActiveParamsAtHook("hook-A");
    std::set<std::string> expectedAtA        = {"I", "count-AB-hook-A", "count-AB-hook-B"};
    EXPECT_EQUAL(std::set<std::string>(paramsAtA.begin(), paramsAtA.end()), expectedAtA);

    std::unordered_set<std::string> paramsAtB = plume::Manager::getActiveParamsAtHook("hook-B");
    std::set<std::string> expectedAtB        = {"I", "J", "count-AB-hook-A", "count-AB-hook-B"};
    EXPECT_EQUAL(std::set<std::string>(paramsAtB.begin(), paramsAtB.end()), expectedAtB);

    EXPECT(plume::Manager::isParamRequestedAtHook("J", "hook-B"));
    EXPECT_NOT(plume::Manager::isParamRequestedAtHook("J", "hook-A"));

    // the plugin still receives "J" (data feeding is not per hook), and the union of the per-hook
    // sets is still the global set
    EXPECT(plume::Manager::isParamRequested("J"));
    std::set<std::string> unionOfHooks;
    for (const auto& hook : plume::Manager::registeredHooks()) {
        auto params = plume::Manager::getActiveParamsAtHook(hook);
        unionOfHooks.insert(params.begin(), params.end());
    }
    auto globalParams = plume::Manager::getActiveParams();
    EXPECT_EQUAL(unionOfHooks, std::set<std::string>(globalParams.begin(), globalParams.end()));
}


CASE("test_plugin_rejected_when_param_not_offered_at_hook") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    std::string mgr_conf_str = R"YAML(
    plugins:
      - lib: hook_plugins
        name: HookPluginA
        core-config: {}
    )YAML";

    eckit::YAMLConfiguration mgr_cfg(mgr_conf_str);
    plume::Manager::configure(mgr_cfg);

    // HookPluginA needs "I" at "hook-A", but the model only keeps "I" current at "hook-B"
    plume::Protocol offers;
    offers.offerAt<int>("I", "always", "param I", {"hook-B"});
    offers.offer<int>("count-A", "always", "counter for HookPluginA");
    offers.offerHook("hook-A", "the first hook point");
    offers.offerHook("hook-B", "the second hook point");

    plume::Manager::negotiate(offers);

    EXPECT_NOT(plume::Manager::isPluginActivated("HookPluginA"));
    EXPECT_NOT(plume::Manager::isHookActive("hook-A"));
}


CASE("test_offer_scoped_to_unregistered_hook") {

    ManagerTestAccess::reset();
    EXPECT_NOT(plume::Manager::isConfigured());

    eckit::YAMLConfiguration mgr_cfg(managerConfig);
    plume::Manager::configure(mgr_cfg);

    // a param offered at a hook point the model never registers is a model-side mistake
    plume::Protocol offers = makeOffers();
    offers.offerAt<int>("K", "always", "param K", {"hook-Z"});

    EXPECT_THROWS_AS(plume::Manager::negotiate(offers), eckit::BadValue);
}


//----------------------------------------------------------------------------------------------------------------------

}  // namespace plume::test

int main(int argc, char** argv) {
    return run_tests(argc, argv);
}
