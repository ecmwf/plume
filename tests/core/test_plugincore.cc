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
#include <map>
#include <set>
#include <string>

#include "eckit/testing/Test.h"
#include "eckit/config/LocalConfiguration.h"
#include "eckit/exception/Exceptions.h"
#include "plume/PluginCore.h"
#include "plume/data/ModelData.h"


using namespace eckit::testing;

namespace plume::test {


// A dummy PluginCore
class DummyPluginCore : public plume::PluginCore {
public:
    DummyPluginCore(const eckit::Configuration& config): plume::PluginCore(config) {};
    virtual ~DummyPluginCore() {};
    constexpr static const char* type() { return "dummy_plugincore"; }
    virtual void setup() override {};
    virtual void teardown() override {};
    virtual void run() override {};
};


CASE("test plugin 1") {

    DummyPluginCore plugincore{eckit::LocalConfiguration()};

    EXPECT_NO_THROW( plugincore.setup() );
    EXPECT_NO_THROW( plugincore.run() );
    EXPECT_NO_THROW( plugincore.teardown() );

}

// A PluginCore that records, from within each of its methods, which of its params are in scope
class ScopeProbePluginCore : public plume::PluginCore {
public:
    using Answers = std::map<std::string, bool>;

    ScopeProbePluginCore(const eckit::Configuration& config) : plume::PluginCore(config) {}
    constexpr static const char* type() { return "scope_probe_plugincore"; }

    void setup() override { inSetup = probe(); }
    void teardown() override { inTeardown = probe(); }
    void run() override {
        inRun = probe();
        // reading a param is permitted whether or not it is in scope
        sumRead = modelData().getParam<int>("a") + modelData().getParam<int>("b") + modelData().getParam<int>("c");
        if (throwInRun) {
            throw eckit::UserError("ScopeProbePluginCore: failing on request", Here());
        }
    }

    // "a", "b", "c" are in the view of the plugincore; "x" is not
    Answers probe() {
        Answers answers;
        for (const std::string name : {"a", "b", "c", "x"}) {
            answers[name] = modelData().isInScope(name);
        }
        return answers;
    }

    Answers inSetup;
    Answers inRun;
    Answers inTeardown;
    int sumRead     = 0;
    bool throwInRun = false;
};


CASE("test params in scope") {

    const ScopeProbePluginCore::Answers nothing = {{"a", false}, {"b", false}, {"c", false}, {"x", false}};

    // Model data, without any write-back tracker: the in-scope query does not depend on write-back
    plume::data::ModelData data;
    data.createParam("a", 1);
    data.createParam("b", 2);
    data.createParam("c", 4);
    data.createParam("x", 8);

    // nothing is ever in scope on the model-facing instance
    EXPECT_NOT(data.isInScope("a"));

    // the plugincore negotiated "a", "b" and "c" ("b" at every hook point), not "x"
    ScopeProbePluginCore plugincore{eckit::LocalConfiguration()};
    plugincore.grabData(data.filter(std::set<std::string>{"a", "b", "c"}, "scope-probe"));

    const std::set<std::string> scopeAtFirstHook  = {"a", "b"};
    const std::set<std::string> scopeAtSecondHook = {"b", "c"};

    // outside a run, nothing is in scope
    plugincore.setup();
    EXPECT(plugincore.inSetup == nothing);

    // first hook point: "a" and "b" in scope, "c" is not; "x" was not negotiated and asking is not an error
    EXPECT_NO_THROW(plugincore.runScoped(scopeAtFirstHook));
    EXPECT(plugincore.inRun == (ScopeProbePluginCore::Answers{{"a", true}, {"b", true}, {"c", false}, {"x", false}}));
    EXPECT_EQUAL(plugincore.sumRead, 7);  // "c" has been read although it is not in scope

    // the scope is cleared when run() returns
    EXPECT(plugincore.probe() == nothing);

    // second hook point: the scope follows the invocation
    EXPECT_NO_THROW(plugincore.runScoped(scopeAtSecondHook));
    EXPECT(plugincore.inRun == (ScopeProbePluginCore::Answers{{"a", false}, {"b", true}, {"c", true}, {"x", false}}));

    // an empty scope
    EXPECT_NO_THROW(plugincore.runScoped(std::set<std::string>{}));
    EXPECT(plugincore.inRun == nothing);

    // the scope is cleared when run() throws as well
    plugincore.throwInRun = true;
    EXPECT_THROWS_AS(plugincore.runScoped(scopeAtFirstHook), eckit::UserError);
    EXPECT(plugincore.inRun == (ScopeProbePluginCore::Answers{{"a", true}, {"b", true}, {"c", false}, {"x", false}}));
    EXPECT(plugincore.probe() == nothing);
    plugincore.throwInRun = false;

    // a plain run(), as in setup and teardown, has nothing in scope
    plugincore.run();
    EXPECT(plugincore.inRun == nothing);

    plugincore.teardown();
    EXPECT(plugincore.inTeardown == nothing);

    // the plugincore must not outlive the model data it shares
    plugincore.releaseData();
}


CASE("test runScoped without data") {

    // a plugincore that has not been fed any data is simply run
    DummyPluginCore plugincore{eckit::LocalConfiguration()};
    const std::set<std::string> scope = {"a"};
    EXPECT_NO_THROW(plugincore.runScoped(scope));
}

//----------------------------------------------------------------------------------------------------------------------

}  // namespace plume::test

int main(int argc, char** argv) {
    return run_tests(argc, argv);
}