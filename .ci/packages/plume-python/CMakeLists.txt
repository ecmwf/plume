# (C) Copyright 2026- ECMWF.
#
# This software is licensed under the terms of the Apache Licence Version 2.0
# which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
#
# In applying this licence, ECMWF does not waive the privileges and immunities
# granted to it by virtue of its status as an intergovernmental organisation nor
# does it submit to any jurisdiction.

# The Python bindings of the NWP emulator and their tests, against an installed plume:
#   cmake -S .ci/packages/plume-python -B build -DCMAKE_PREFIX_PATH=<plume and its deps>

cmake_minimum_required( VERSION 3.18 FATAL_ERROR )

find_package( ecbuild 3.5 REQUIRED )

project( plume-python VERSION 0.0.0 LANGUAGES CXX )

set( CMAKE_CXX_STANDARD 17 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )

# plume's package config does not look for its dependencies.
find_package( eckit REQUIRED )
find_package( atlas REQUIRED )
find_package( eccodes REQUIRED )
find_package( plume REQUIRED )
find_package( Python 3.11 REQUIRED COMPONENTS Interpreter Development )
find_package( pybind11 3.0.1 REQUIRED )

enable_testing()

# What plume's own build sets for these directories
set( HAVE_NWP_EMULATOR_dp 1 )
set( NWP_EMULATOR_DEFINITIONS_dp WITH_NWP_EMULATOR_DOUBLE_PRECISION )
set( PYNWP_EMULATOR_STAGING "${CMAKE_BINARY_DIR}/pynwp_emulator-staging" )
file( MAKE_DIRECTORY "${PYNWP_EMULATOR_STAGING}/nwp_emulator_bindings" )
set( PYNWP_EMULATOR_FINDLIBS_ENV
     "ECCODES_DIR=${eccodes_BASE_DIR}"
     "PLUME_NWP_EMULATOR_DP_DIR=${plume_BASE_DIR}"
     "FINDLIBS_DISABLE_PACKAGE=yes" )

set( _repo "${CMAKE_CURRENT_SOURCE_DIR}/../../.." )
add_subdirectory( "${_repo}/src/bindings" bindings )
add_subdirectory( "${_repo}/src/pynwp_emulator" pynwp_emulator )
add_subdirectory( "${_repo}/tests/pynwp_emulator" tests )
