cmake_minimum_required(VERSION 3.8)
project(LibTIFF)

set(Source_Files
	"tif_aux.c"
	"tif_close.c"
	"tif_codec.c"
	"tif_color.c"
	"tif_compress.c"
	"tif_dir.c"
	"tif_dirinfo.c"
	"tif_dirread.c"
	"tif_dirwrite.c"
	"tif_dumpmode.c"
	"tif_error.c"
	"tif_extension.c"
	"tif_fax3.c"
	"tif_fax3sm.c"
	"tif_flush.c"
	"tif_getimage.c"
	"tif_jpeg.c"
	"tif_luv.c"
	"tif_lzw.c"
	"tif_next.c"
	"tif_ojpeg.c"
	"tif_open.c"
	"tif_packbits.c"
	"tif_pixarlog.c"
	"tif_predict.c"
	"tif_print.c"
	"tif_read.c"
	"tif_strip.c"
	"tif_swab.c"
	"tif_thunder.c"
	"tif_tile.c"
	"tif_version.c"
	"tif_warning.c"
	"tif_write.c"
	"tif_zip.c"
)

set(Header_Files
	"t4.h"
	"tif_config.h"
	"tif_dir.h"
	"tif_fax3.h"
	"tif_predict.h"
	"tiff.h"
	"tiffio.h"
	"tiffiop.h"
	"tiffvers.h"
	"uvcode.h"
)

set_source_files_properties(
	tif_aux.c
	tif_close.c
	tif_codec.c
	tif_color.c
	tif_compress.c
	tif_dir.c
	tif_dirinfo.c
	tif_dirread.c
	tif_dirwrite.c
	tif_dumpmode.c
	tif_error.c
	tif_extension.c
	tif_fax3.c
	tif_fax3sm.c
	tif_flush.c
	tif_getimage.c
	tif_jpeg.c
	tif_luv.c
	tif_lzw.c
	tif_next.c
	tif_ojpeg.c
	tif_open.c
	tif_packbits.c
	tif_pixarlog.c
	tif_predict.c
	tif_print.c
	tif_read.c
	tif_strip.c
	tif_swab.c
	tif_thunder.c
	tif_tile.c
	tif_version.c
	tif_warning.c
	tif_write.c
	tif_zip.c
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
		$<$<CXX_COMPILER_ID:MSVC>:/wd4028>
		$<$<CXX_COMPILER_ID:MSVC>:/wd4311>
		$<$<CXX_COMPILER_ID:MSVC>:/wd4133>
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
