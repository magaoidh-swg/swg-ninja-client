# One case of w64a_01_arch_gate: cmake -DGATE=<cmake/SwgArchGate.cmake> -DPTR=<pointer size> -DID=<architecture id> -DREQ=<requested> -P gate_case.cmake
# Prints "SWG_ARCH=<arch>" when the gate accepts, else stops with the gate's FATAL_ERROR.
cmake_minimum_required(VERSION 3.20)
include("${GATE}")
swg_arch_resolve("${PTR}" "${ID}" "${REQ}" arch)
message(STATUS "SWG_ARCH=${arch}")
