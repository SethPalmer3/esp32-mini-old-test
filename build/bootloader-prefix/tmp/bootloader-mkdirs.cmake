# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/seth/esp/esp-idf/components/bootloader/subproject"
  "/home/seth/esp32_mini_oled/build/bootloader"
  "/home/seth/esp32_mini_oled/build/bootloader-prefix"
  "/home/seth/esp32_mini_oled/build/bootloader-prefix/tmp"
  "/home/seth/esp32_mini_oled/build/bootloader-prefix/src/bootloader-stamp"
  "/home/seth/esp32_mini_oled/build/bootloader-prefix/src"
  "/home/seth/esp32_mini_oled/build/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/seth/esp32_mini_oled/build/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/seth/esp32_mini_oled/build/bootloader-prefix/src/bootloader-stamp${cfgdir}") # cfgdir has leading slash
endif()
