# A project that uses an installed failsafe: find_package(failsafe) alone must bring
# failsafe and the dependencies it ships (termcolor, utf8cpp, tl::expected).
#
#   cmake -S test/install_consumer -B consumer -DCMAKE_PREFIX_PATH=<failsafe prefix>
cmake_minimum_required(VERSION 3.20)
project(failsafe_install_consumer LANGUAGES CXX)

find_package(failsafe REQUIRED CONFIG)

add_executable(failsafe_install_consumer main.cc)
target_link_libraries(failsafe_install_consumer PRIVATE neutrino::failsafe)
