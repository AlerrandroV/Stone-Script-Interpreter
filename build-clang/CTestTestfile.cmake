# CMake generated Testfile for 
# Source directory: /home/user/stone-script-interpreter
# Build directory: /home/user/stone-script-interpreter/build-clang
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(source "/home/user/stone-script-interpreter/build-clang/test_source")
set_tests_properties(source PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;56;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(lexer "/home/user/stone-script-interpreter/build-clang/test_lexer")
set_tests_properties(lexer PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;56;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(parser "/home/user/stone-script-interpreter/build-clang/test_parser")
set_tests_properties(parser PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;56;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(interpreter "/home/user/stone-script-interpreter/build-clang/test_interpreter")
set_tests_properties(interpreter PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;56;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(runtime "/home/user/stone-script-interpreter/build-clang/test_runtime")
set_tests_properties(runtime PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;56;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(script_art "/home/user/stone-script-interpreter/build-clang/mindstone" "--check" "/home/user/stone-script-interpreter/tests/scripts/art.stone")
set_tests_properties(script_art PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;63;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(script_collections "/home/user/stone-script-interpreter/build-clang/mindstone" "--check" "/home/user/stone-script-interpreter/tests/scripts/collections.stone")
set_tests_properties(script_collections PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;63;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(script_farming "/home/user/stone-script-interpreter/build-clang/mindstone" "--check" "/home/user/stone-script-interpreter/tests/scripts/farming.stone")
set_tests_properties(script_farming PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;63;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(script_objects "/home/user/stone-script-interpreter/build-clang/mindstone" "--check" "/home/user/stone-script-interpreter/tests/scripts/objects.stone")
set_tests_properties(script_objects PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;63;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(script_rogue "/home/user/stone-script-interpreter/build-clang/mindstone" "--check" "/home/user/stone-script-interpreter/tests/scripts/rogue.stone")
set_tests_properties(script_rogue PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;63;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(example_hello "/home/user/stone-script-interpreter/build-clang/mindstone" "--no-storage" "--seed" "3" "--frames" "300" "--press" "20:down" "--press" "60:left" "/home/user/stone-script-interpreter/examples/hello.ss")
set_tests_properties(example_hello PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;68;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
add_test(example_snake "/home/user/stone-script-interpreter/build-clang/mindstone" "--no-storage" "--seed" "3" "--frames" "300" "--press" "20:down" "--press" "60:left" "/home/user/stone-script-interpreter/examples/snake.ss")
set_tests_properties(example_snake PROPERTIES  _BACKTRACE_TRIPLES "/home/user/stone-script-interpreter/CMakeLists.txt;68;add_test;/home/user/stone-script-interpreter/CMakeLists.txt;0;")
