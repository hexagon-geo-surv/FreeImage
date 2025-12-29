cmake_minimum_required(VERSION 3.8)
project(LibPNG)

set(Source_Files
	"png.c"
	"pngerror.c"
	"pngget.c"
	"pngmem.c"
	"pngpread.c"
	"pngread.c"
	"pngrio.c"
	"pngrtran.c"
	"pngrutil.c"
	"pngset.c"
	"pngtrans.c"
	"pngwio.c"
	"pngwrite.c"
	"pngwtran.c"
	"pngwutil.c"
)

set(Header_Files
	"png.h"
	"pngconf.h"
	"pngpriv.h"
)

set_source_files_properties(
	png.c
	pngerror.c
	pngget.c
	pngmem.c
	pngpread.c
	pngread.c
	pngrio.c
	pngrtran.c
	pngrutil.c
	pngset.c
	pngtrans.c
	pngwio.c
	pngwrite.c
	pngwtran.c
	pngwutil.c
PROPERTIES LANGUAGE C)

source_group("Source_Files" FILES ${Source_Files})
source_group("Header_Files" FILES ${Header_Files})

add_library(${PROJECT_NAME} STATIC
	${Source_Files}
	${Header_Files}
)

get_property(COMMON_PRIVATE_COMPILE_OPTIONS
	GLOBAL PROPERTY CONFIGURATION_COMMON_PRIVATE_COMPILE_OPTIONS)

target_compile_options(${PROJECT_NAME}
	PRIVATE
		${COMMON_PRIVATE_COMPILE_OPTIONS}
		$<$<CXX_COMPILER_ID:GNU,Clang>:-fvisibility=hidden>
)

get_property(COMMON_PRIVATE_COMPILE_DEFINITIONS
	GLOBAL PROPERTY CONFIGURATION_COMMON_PRIVATE_COMPILE_DEFINITIONS)
 
if(${CMAKE_SYSTEM_NAME} STREQUAL Linux)
	set_target_properties(${PROJECT_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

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
