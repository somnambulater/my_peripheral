# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/moon/esp-idf/components/bootloader/subproject"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/tmp"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/src/bootloader-stamp"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/src"
  "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/moon/my_peripheral/desktop-hub/build/bootloader-prefix/src/bootloader-stamp${cfgdir}") # cfgdir has leading slash
endif()
