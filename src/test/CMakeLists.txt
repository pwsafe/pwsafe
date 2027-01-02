set (TEST_SRCS
  AESTest.cpp AliasShortcutTest.cpp FileV3Test.cpp ItemAttTest.cpp OSTest.cpp BlowFishTest.cpp
  FileV4Test.cpp ItemDataTest.cpp SHA256Test.cpp SHA1Test.cpp CommandsTest.cpp ItemFieldTest.cpp
  StringXTest.cpp coretest.cpp HMAC_SHA256Test.cpp HMAC_SHA1Test.cpp KeyWrapTest.cpp TwoFishTest.cpp
  AuxParseTest.cpp UtilTest.cpp FileEncDecTest.cpp ImportTextTest.cpp ImportXmlTest.cpp TOTPTest.cpp Base32Test.cpp
  ValidateTest.cpp MRUListTest.cpp RUEListTest.cpp SearchUtilsTest.cpp HashItersTest.cpp
  FilterKeyTest.cpp)

if (WIN32)
  list (APPEND TEST_SRCS ../core/core.rc2)
  set_source_files_properties(../core/core.rc2 PROPERTIES LANGUAGE RC)
endif(WIN32)


# Setup test data
file (MAKE_DIRECTORY "data")
file (COPY "data/image1.jpg" DESTINATION "data")
file (COPY "data/text1.txt" DESTINATION "data")
file (COPY "data/w-v2.dat" DESTINATION "data")
file (COPY "data/v2-ascii-padding.dat" DESTINATION "data")
file (COPY "data/v2-invalid-utf8-padding.dat" DESTINATION "data")
file (COPY "data/v17-padding.dat" DESTINATION "data")
file (COPY "data/import-text-unit-test1.txt" DESTINATION "data")
file (COPY "data/import-text-unit-test2.csv" DESTINATION "data")
file (COPY "data/import-text-unit-test3.csv" DESTINATION "data")
file (COPY "data/import-text-unit-test4.csv" DESTINATION "data")
file (COPY "data/import-text-unit-test5.csv" DESTINATION "data")
file (COPY "${PROJECT_SOURCE_DIR}/xml/pwsafe.xsd" DESTINATION "${PROJECT_BINARY_DIR}")
file (COPY "${PROJECT_SOURCE_DIR}/xml/pwsafe_filter.xsd" DESTINATION "${PROJECT_BINARY_DIR}")

add_executable(coretest ${TEST_SRCS})
# PWSdirs::GetXMLDir() looks for the filter schema next to the executable
add_custom_command(TARGET coretest POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${PROJECT_SOURCE_DIR}/xml/pwsafe_filter.xsd" "$<TARGET_FILE_DIR:coretest>")
if (MSVC)
set_target_properties(coretest PROPERTIES EXCLUDE_FROM_DEFAULT_BUILD_RELEASE 1)
target_link_libraries(coretest gtest core os Rpcrt4 bcrypt harden_interface)
elseif (APPLE)
target_link_libraries(coretest gtest core os pthread ${wxWidgets_LIBRARIES} "-framework CoreFoundation" "-framework CoreServices")
else ()
target_link_libraries(coretest gtest core os uuid pthread magic ${wxWidgets_LIBRARIES} Xtst X11)
endif()
if (XercesC_LIBRARY)
  target_link_libraries(coretest ${XercesC_LIBRARY})
endif (XercesC_LIBRARY)

target_link_libraries(coretest harden_interface)

add_test(NAME Coretests
  COMMAND coretest
  )