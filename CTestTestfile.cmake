# CMake generated Testfile for 
# Source directory: /home/nokna/Codes/C/TinyEDA
# Build directory: /home/nokna/Codes/C/TinyEDA
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("netlist_selftest" "/home/nokna/Codes/C/TinyEDA/netlist_selftest")
set_tests_properties("netlist_selftest" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/netlist_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;296;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("orcad_netlist_selftest" "/home/nokna/Codes/C/TinyEDA/orcad_netlist_selftest")
set_tests_properties("orcad_netlist_selftest" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/orcad_netlist_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;309;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("projectxml_selftest" "/home/nokna/Codes/C/TinyEDA/projectxml_selftest")
set_tests_properties("projectxml_selftest" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/projectxml_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;319;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("metadata_selftest" "/home/nokna/Codes/C/TinyEDA/metadata_selftest")
set_tests_properties("metadata_selftest" PROPERTIES  WORKING_DIRECTORY "/home/nokna/Codes/C/TinyEDA" _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/metadata_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;328;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("kicad_export_demo" "/home/nokna/Codes/C/TinyEDA/kicad_export_demo")
set_tests_properties("kicad_export_demo" PROPERTIES  WORKING_DIRECTORY "/home/nokna/Codes/C/TinyEDA" _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/kicad_export_demo" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;345;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("verilator_selftest" "/home/nokna/Codes/C/TinyEDA/verilator_selftest")
set_tests_properties("verilator_selftest" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/verilator_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;362;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
add_test("verilog_bridge_selftest" "/home/nokna/Codes/C/TinyEDA/verilog_bridge_selftest")
set_tests_properties("verilog_bridge_selftest" PROPERTIES  WORKING_DIRECTORY "/home/nokna/Codes/C/TinyEDA" _CMAKE_TEST_BUILD_DEPENDS "/home/nokna/Codes/C/TinyEDA/verilog_bridge_selftest" _BACKTRACE_TRIPLES "/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;388;add_test;/home/nokna/Codes/C/TinyEDA/CMakeLists.txt;0;")
subdirs("_deps/wxwidgets-build")
subdirs("_deps/jsoncpp-build")
subdirs("_deps/md4c-build")
