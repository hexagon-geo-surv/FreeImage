cmake_minimum_required(VERSION 3.8)
project(LibJPEG)

set(Source_Files
	"jaricom.c"
	"jcapimin.c"
	"jcapistd.c"
	"jcarith.c"
	"jccoefct.c"
	"jccolor.c"
	"jcdctmgr.c"
	"jchuff.c"
	"jcinit.c"
	"jcmainct.c"
	"jcmarker.c"
	"jcmaster.c"
	"jcomapi.c"
	"jcparam.c"
	"jcprepct.c"
	"jcsample.c"
	"jctrans.c"
	"jdapimin.c"
	"jdapistd.c"
	"jdarith.c"
	"jdatadst.c"
	"jdatasrc.c"
	"jdcoefct.c"
	"jdcolor.c"
	"jddctmgr.c"
	"jdhuff.c"
	"jdinput.c"
	"jdmainct.c"
	"jdmarker.c"
	"jdmaster.c"
	"jdmerge.c"
	"jdpostct.c"
	"jdsample.c"
	"jdtrans.c"
	"jerror.c"
	"jfdctflt.c"
	"jfdctfst.c"
	"jfdctint.c"
	"jidctflt.c"
	"jidctfst.c"
	"jidctint.c"
	"jmemmgr.c"
	"jmemnobs.c"
	"jquant1.c"
	"jquant2.c"
	"jutils.c"
	"transupp.c"
)

set(Header_Files
	"jconfig.h"
	"jdct.h"
	"jerror.h"
	"jinclude.h"
	"jmemsys.h"
	"jmorecfg.h"
	"jpegint.h"
	"jpeglib.h"
	"jversion.h"
	"transupp.h"
)

set_source_files_properties(
	jaricom.c
	jcapimin.c
	jcapistd.c
	jcarith.c
	jccoefct.c
	jccolor.c
	jcdctmgr.c
	jchuff.c
	jcinit.c
	jcmainct.c
	jcmarker.c
	jcmaster.c
	jcomapi.c
	jcparam.c
	jcprepct.c
	jcsample.c
	jctrans.c
	jdapimin.c
	jdapistd.c
	jdarith.c
	jdatadst.c
	jdatasrc.c
	jdcoefct.c
	jdcolor.c
	jddctmgr.c
	jdhuff.c
	jdinput.c
	jdmainct.c
	jdmarker.c
	jdmaster.c
	jdmerge.c
	jdpostct.c
	jdsample.c
	jdtrans.c
	jerror.c
	jfdctflt.c
	jfdctfst.c
	jfdctint.c
	jidctflt.c
	jidctfst.c
	jidctint.c
	jmemmgr.c
	jmemnobs.c
	jquant1.c
	jquant2.c
	jutils.c
	transupp.c
PROPERTIES LANGUAGE C)

source_group("Source_Files" FILES ${Source_Files})
source_group("Header_Files" FILES ${Header_Files})

add_library(${PROJECT_NAME} STATIC
	${Source_Files}
	${Header_Files}
)

get_property(COMMON_PRIVATE_COMPILE_OPTIONS
	GLOBAL PROPERTY CONFIGURATION_COMMON_PRIVATE_COMPILE_OPTIONS)
 
if(${CMAKE_SYSTEM_NAME} STREQUAL Linux)
	set_target_properties(${PROJECT_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

target_compile_options(${PROJECT_NAME}
	PRIVATE
		${COMMON_PRIVATE_COMPILE_OPTIONS}
		$<$<CXX_COMPILER_ID:MSVC>:/wd4028>
		$<$<CXX_COMPILER_ID:GNU,Clang>:-fvisibility=hidden>
)

get_property(COMMON_PRIVATE_COMPILE_DEFINITIONS
	GLOBAL PROPERTY CONFIGURATION_COMMON_PRIVATE_COMPILE_DEFINITIONS)

target_compile_definitions(${PROJECT_NAME}
	PRIVATE
		${COMMON_PRIVATE_COMPILE_DEFINITIONS}
		$<$<CXX_COMPILER_ID:MSVC>:_LIB>
		$<$<PLATFORM_ID:WindowsCE>:NO_GETENV>
)

target_link_libraries(${PROJECT_NAME}
	PRIVATE
		ZLib
)

install(TARGETS ${PROJECT_NAME}
	LIBRARY DESTINATION  ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}
	ARCHIVE DESTINATION  ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}
	RUNTIME DESTINATION  ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}
)

install(
	DIRECTORY
		${CMAKE_CURRENT_SOURCE_DIR}
	DESTINATION
		${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_INCLUDEDIR}/FreeImageLeicaLib
	FILES_MATCHING
		PATTERN "*.h"
)

if("${CMAKE_SYSTEM_NAME}" STREQUAL "Windows" OR "${CMAKE_SYSTEM_NAME}" STREQUAL "WindowsCE")
	set_target_properties(${PROJECT_NAME}
		PROPERTIES
			PDB_NAME_RELEASE ${PROJECT_NAME}
			PDB_NAME_DEBUG ${PROJECT_NAME}${CMAKE_DEBUG_POSTFIX}
			COMPILE_PDB_NAME_RELEASE ${PROJECT_NAME}
			COMPILE_PDB_NAME_DEBUG ${PROJECT_NAME}${CMAKE_DEBUG_POSTFIX}
	)
	set(PDB_DESTINATION $<$<BOOL:${BUILD_SHARED_LIBS}>:${CMAKE_INSTALL_BINDIR}>$<$<NOT:$<BOOL:${BUILD_SHARED_LIBS}>>:${CMAKE_INSTALL_LIBDIR}>)
	install(
		FILES
			${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${PROJECT_NAME}$<$<CONFIG:Debug>:${CMAKE_DEBUG_POSTFIX}>.pdb
		DESTINATION
			${CMAKE_INSTALL_PREFIX}/${PDB_DESTINATION}
	)
endif()
