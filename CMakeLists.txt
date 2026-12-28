cmake_minimum_required(VERSION 3.23.0)
#set(CMAKE_CXX_SYSROOT_FLAG_CODE "list(APPEND CMAKE_CXX_SOURCE_FILE_EXTENSIONS cc)")
project(pgadmin3 VERSION 1.27.0)
include_directories(. include)
set(PRECOMP_FILE precomp.h)
if(NOT CROSS_COMPILE)
    include_directories(include/libssh2)
	find_package(LibXslt REQUIRED)
	if(NOT LIBXSLT_FOUND)
	    message(SEND_ERROR "Failed to find LibXslt")
	    return()
	else()
	    include_directories(${LIBXSLT_INCLUDE_DIR})
	    link_libraries(${LIBXSLT_LIBRARIES})
            message(STATUS "path libxslt = ${LIBXSLT_LIBRARIES}")
	endif()
	find_package(LibXml2 REQUIRED)
	if(NOT LIBXML2_FOUND)
	    message(SEND_ERROR "Failed to find LibXml2")
	    return()
	else()
	    include_directories(${LIBXML2_INCLUDE_DIR})
	    link_libraries(${LIBXML2_LIBRARIES})
            message(STATUS "path libxml2 = ${LIBXML2_LIBRARIES}")
	endif()
	find_package(wxWidgets 3.2 REQUIRED stc aui base net core xrc html xml)
	if(NOT wxWidgets_FOUND)
	    message(SEND_ERROR "Failed to find wxWidgets ")
	    return()
	else()
	    include(${wxWidgets_USE_FILE})
	    include_directories(${wxWidgets_INCLUDE_DIRS})
	    link_libraries(${wxWidgets_LIBRARIES})
            message(STATUS "path wxwidgets = ${wxWidgets_LIBRARIES} inclure = ${wxWidgets_INCLUDE_DIRS}")
	endif()

	find_package(PostgreSQL REQUIRED)
	if(NOT PostgreSQL_FOUND)
	    message(SEND_ERROR "Failed to find PostgreSql")
	    return()
	else()
	    include_directories(${PostgreSQL_INCLUDE_DIRS})
	    include_directories(${PostgreSQL_INCLUDE_DIRS}/server)
	    link_libraries(${PostgreSQL_LIBRARIES})
            message(STATUS "path postgresql= ${PostgreSQL_LIBRARIES}")
	endif()
     add_compile_definitions(WX_PRECOMP PG_SSL)
     set(COMPILE_FLAG "-Wall -Wno-unused-function -Wno-deprecated-declarations -Wno-deprecated -Wno-reorder")
else()
#windows
set(COMPILE_FLAG "-Wno-unused-function -Wno-deprecated-declarations -Wno-deprecated")
endif()


add_compile_definitions(wxUSE_UNICODE)
add_compile_definitions(EMBED_XRC)
add_compile_options(-Wno-narrowing)
list(APPEND CMAKE_CXX_SOURCE_FILE_EXTENSIONS c)
SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMPILE_FLAG}")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
file(GLOB_RECURSE SOURCES
    agent/*.c*
    ctl/*.c*
    db/*.c*
    dd/*.c* debugger/*.c* dlg/*.c* frm/*.c*
    gqb/*.c*
     hotdraw/*.c* ogl/*.c* pgscript/*.c*
     pro_scheduler/*.c* schema/*.c* slony/*.c* ui/xrcDialogs.cpp utils/*.c*
	 globalvar.cpp
)

##########################################################
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	set(RPATH ".")
	list(APPEND CMAKE_BUILD_RPATH ${RPATH})
	add_compile_definitions(_DEBUG DEBUG)
endif()
add_library( ${PROJECT_NAME}_lib STATIC ${SOURCES} )
add_executable(${PROJECT_NAME} pgAdmin3.cpp )
target_include_directories(${PROJECT_NAME}_lib PUBLIC . include )
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_lib )

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
# После сборки — разделить символы и приложение
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Extracting debug symbols..."
    COMMAND objcopy --only-keep-debug ${PROJECT_NAME} ${PROJECT_NAME}.debug
    COMMAND objcopy --strip-debug ${PROJECT_NAME}
    COMMAND objcopy --add-gnu-debuglink=${PROJECT_NAME}.debug ${PROJECT_NAME}
    COMMENT "Split debug symbols into separate .debug file"
    VERBATIM
)
endif()
target_compile_definitions(${PROJECT_NAME} PRIVATE  $<$<CONFIG:Debug>:_DEBUG>)
#target_sources(${PROJECT_NAME} PUBLIC pgAdmin3.cpp ${SOURCES})
if(CROSS_COMPILE STREQUAL "Windows")
  ENABLE_LANGUAGE(RC)
  set(CMAKE_RC_COMPILER_INIT windres)
  set(RC_FILE pgAdmin3.rc)
  SET(CMAKE_RC_COMPILE_OBJECT
    "<CMAKE_RC_COMPILER> <FLAGS> -v -O coff -I ${WXWIN}/include <DEFINES> -i <SOURCE> -o <OBJECT>")
  target_sources(${PROJECT_NAME} PRIVATE ${RC_FILE})
  message(STATUS "Use RC file ${RC_FILE}")
endif()

if (PRECOMP_FILE)
   target_precompile_headers(${PROJECT_NAME} PUBLIC include/${PRECOMP_FILE})
   message(STATUS "Precompile header include/${PRECOMP_FILE}")
endif()
if(CROSS_COMPILE STREQUAL "Windows")
        add_compile_definitions(NDEBUG WIN32 WXPRECOMP WINVER=0x0600 STRICT wxUSE_UNICODE=1 PG_SSL)
	
	include_directories(${WXWIN}/msw-build/lib/wx/include/x86_64-w64-mingw32-msw-unicode-3.2 ${WXWIN}/include ${PGDIR}/include ${PGDIR}/include/server )
	include_directories(${PGBUILD}/libxml2/include ${PGBUILD}/libxslt/include ${PGBUILD}/iconv/include  )
else()
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	add_subdirectory(tests)
	endif()
endif()



set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
string(TOLOWER ${PROJECT_NAME} CPACK_PACKAGE_NAME)
set(CPACK_PACKAGE_VENDOR "levinsv")
set(CPACK_PACKAGE_CONTACT "https://github.com/levinsv")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Administration and development platform for the PostgreSQL")
SET(CPACK_PACKAGE_DESCRIPTION_FILE "${CMAKE_SOURCE_DIR}/README.md")
set(CPACK_PACKAGE_VERSION_MAJOR ${VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${VERSION_MINOR})
SET(CPACK_PACKAGE_INSTALL_DIRECTORY ${CPACK_PACKAGE_NAME})
SET(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})


install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

# Установка переводов
install(DIRECTORY pkg/i18n/ DESTINATION share/${PROJECT_NAME}/i18n PATTERN "*.po" EXCLUDE)
#Иконки в svg
install(DIRECTORY pkg/svg/ DESTINATION share/${PROJECT_NAME}/svg)
#документация
install(DIRECTORY pkg/docs/ DESTINATION share/${PROJECT_NAME}/docs)
#Две стандартные цветовые темы 
install(DIRECTORY pkg/themes/ DESTINATION share/${PROJECT_NAME}/themes)
install(FILES include/images/pgadmin3.svg DESTINATION share/icons)
install(FILES pkg/textcompare_report.template DESTINATION share/${PROJECT_NAME})
install(FILES pkg/${PROJECT_NAME}.desktop DESTINATION share/applications)
install(FILES pkg/settings.ini DESTINATION share/${PROJECT_NAME})
install(DIRECTORY pkg/plugins.d/ DESTINATION share/${PROJECT_NAME}/plugins.d)

set(CPACK_RPM_PACKAGE_CHANGELOG_FILE "${CMAKE_SOURCE_DIR}/changelog.md")

#set(CPACK_PACKAGE_FILE_NAME ${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CPACK_RPM_PACKAGE_RELEASE}.${CPACK_RPM_PACKAGE_ARCHITECTURE})
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_ARCHIVE_BASE_FILE_NAME ${CPACK_PACKAGE_FILE_NAME})
include(CPack)
