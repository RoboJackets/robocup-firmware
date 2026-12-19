# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/narnarfighter007/.espressif/v6.1/esp-idf/components/bootloader/subproject"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/tmp"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/src/bootloader-stamp"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/src"
  "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/narnarfighter007/Documents/ControlBoardTesting/ControlBoard2027_C4L2_Assembly_Test_Integrated/radio/build/bootloader-prefix/src/bootloader-stamp${cfgdir}") # cfgdir has leading slash
endif()
