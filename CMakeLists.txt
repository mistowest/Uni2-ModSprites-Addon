cmake_minimum_required(VERSION 3.16)
project(Uni2-ModSprites-Addon VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
	# Static CRT so the Windows release zip runs without redistributable installs.
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(UNI2_SPRITE_BUILD_GUI "Build the desktop sprite editor frontend (GTK 3 on Linux, Win32 on Windows)" ON)
option(UNI2_SPRITE_BUILD_TESTS "Build unit and integration tests" ON)
option(UNI2_SPRITE_ENABLE_LUA "Build optional sandboxed Lua automation support" ON)

include(GNUInstallDirs)

function(sprite_enable_warnings target)
	if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
	elseif(MSVC)
		target_compile_options(${target} PRIVATE /W4)
	endif()
endfunction()

# ---------------------------------------------------------------------------
# Core: filesystem, SHA-256, JSON reader/writer. No platform UI dependency.
# ---------------------------------------------------------------------------
add_library(sprite_core STATIC
	src/core/src/Fs.cpp
	src/core/src/Sha256.cpp
	src/core/src/JsonRead.cpp
)
target_include_directories(sprite_core PUBLIC src/core/include)
sprite_enable_warnings(sprite_core)

# ---------------------------------------------------------------------------
# Formats: real .cg, .pal, .pat and .ha6 readers (plus in-place .cg writer).
# ---------------------------------------------------------------------------
add_library(sprite_formats STATIC
	src/formats/src/CgFile.cpp
	src/formats/src/PalFile.cpp
	src/formats/src/PatFile.cpp
	src/formats/src/Ha6File.cpp
)
target_include_directories(sprite_formats PUBLIC src/formats/include)
target_link_libraries(sprite_formats PUBLIC sprite_core)
sprite_enable_warnings(sprite_formats)

# ---------------------------------------------------------------------------
# Image: vendored lodepng + indexed/RGBA conversion and preview helpers.
# ---------------------------------------------------------------------------
add_library(sprite_lodepng STATIC third_party/lodepng/lodepng.cpp)
target_include_directories(sprite_lodepng PUBLIC third_party/lodepng)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	target_compile_options(sprite_lodepng PRIVATE -w)
endif()

add_library(sprite_image STATIC src/image/src/Image.cpp)
target_include_directories(sprite_image PUBLIC src/image/include)
target_link_libraries(sprite_image PUBLIC sprite_core PRIVATE sprite_lodepng)
sprite_enable_warnings(sprite_image)

# ---------------------------------------------------------------------------
# Extraction: catalog of sprites, bounds, palettes and .ha6 animation uses.
# ---------------------------------------------------------------------------
add_library(sprite_extraction STATIC src/extraction/src/Catalog.cpp)
target_include_directories(sprite_extraction PUBLIC src/extraction/include)
target_link_libraries(sprite_extraction PUBLIC sprite_formats sprite_image)
sprite_enable_warnings(sprite_extraction)

# ---------------------------------------------------------------------------
# Reconstruction: in-place .cg rebuild using only edited pixel spans.
# ---------------------------------------------------------------------------
add_library(sprite_reconstruction STATIC src/reconstruction/src/Reconstructor.cpp)
target_include_directories(sprite_reconstruction PUBLIC src/reconstruction/include)
target_link_libraries(sprite_reconstruction PUBLIC sprite_formats sprite_image)
sprite_enable_warnings(sprite_reconstruction)

# ---------------------------------------------------------------------------
# Project: versioned project folder, extraction, import, edits, palette.
# ---------------------------------------------------------------------------
add_library(sprite_project STATIC src/project/src/Project.cpp)
target_include_directories(sprite_project PUBLIC src/project/include)
target_link_libraries(sprite_project PUBLIC sprite_reconstruction sprite_extraction)
sprite_enable_warnings(sprite_project)

# ---------------------------------------------------------------------------
# Bundles: portable sprite export/import archives and read-only game install
# discovery. Only indexed PNGs and manifests are transferred; game files are
# never written.
# ---------------------------------------------------------------------------
add_library(sprite_bundles STATIC
	src/bundles/src/Bundle.cpp
	src/bundles/src/GameImport.cpp
)
target_include_directories(sprite_bundles PUBLIC src/bundles/include)
target_link_libraries(sprite_bundles PUBLIC sprite_project PRIVATE sprite_lodepng)
sprite_enable_warnings(sprite_bundles)

# ---------------------------------------------------------------------------
# Integration: Type B variation package validation and offline installation.
# ---------------------------------------------------------------------------
add_library(sprite_integration STATIC src/integration/src/VariantPackage.cpp)
target_include_directories(sprite_integration PUBLIC src/integration/include)
target_link_libraries(sprite_integration PUBLIC sprite_project)
sprite_enable_warnings(sprite_integration)

# ---------------------------------------------------------------------------
# Diagnostics: generic palette-index export (AI-oriented) for every character,
# from a project or a validated Type B package.
# ---------------------------------------------------------------------------
add_library(sprite_diagnostics STATIC src/diagnostics/src/Diagnostics.cpp)
target_include_directories(sprite_diagnostics PUBLIC src/diagnostics/include)
target_link_libraries(sprite_diagnostics PUBLIC sprite_project sprite_integration sprite_bundles sprite_image sprite_formats sprite_core)
sprite_enable_warnings(sprite_diagnostics)

# ---------------------------------------------------------------------------
# Native UNI2-IM add-on (API v7): scans Type B variation packages, generates
# selectable palettes and swaps battle .cg archives in memory through per-side
# shadow palette owners (never writing .cg/.pal into UNI2-IM/Mods/).
# Host-independent selection and state logic lives in sprite_addon_core so it
# can be unit-tested on Linux.
# ---------------------------------------------------------------------------
add_library(sprite_addon_core STATIC src/addon/ModSpritesAddon.cpp)
target_include_directories(sprite_addon_core PUBLIC src/addon)
target_link_libraries(sprite_addon_core PUBLIC sprite_integration sprite_diagnostics)
sprite_enable_warnings(sprite_addon_core)

# The add-on is a 32-bit x86 DLL (PE32 i386) because its hooks target the
# 32-bit game module. Skip the target on 64-bit Windows configurations; build
# it with -A Win32 (or the MinGW i686 toolchain) instead.
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
	add_library(uni2_modsprites_addon SHARED src/addon/AddonEntry.cpp)
	set_target_properties(uni2_modsprites_addon PROPERTIES
		PREFIX ""
		OUTPUT_NAME "Uni2ModSpritesAddon"
	)
	target_compile_definitions(uni2_modsprites_addon PRIVATE
		WIN32_LEAN_AND_MEAN
		NOMINMAX
		_CRT_SECURE_NO_WARNINGS
	)
	target_link_libraries(uni2_modsprites_addon PRIVATE sprite_addon_core)
	if(MSVC)
		# The .def maps stdcall-decorated x86 symbols (_UNI2_AddonInit@8)
		# to the undecorated names UNI2-IM imports.
		target_sources(uni2_modsprites_addon PRIVATE src/addon/Uni2ModSpritesAddon.def)
	elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
		# --kill-at exports UNI2_AddonInit / UNI2_AddonShutdown undecorated
		# (without the x86 stdcall @8/@0 suffixes).
		target_link_options(uni2_modsprites_addon PRIVATE
			-static-libgcc
			-static-libstdc++
			-Wl,--kill-at
		)
	endif()
	sprite_enable_warnings(uni2_modsprites_addon)

	add_custom_command(TARGET uni2_modsprites_addon POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/dist/Uni2-ModSprites-Addon"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/src/addon/addon.ini" "${CMAKE_BINARY_DIR}/dist/Uni2-ModSprites-Addon/addon.ini"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/src/addon/menu.lua" "${CMAKE_BINARY_DIR}/dist/Uni2-ModSprites-Addon/menu.lua"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:uni2_modsprites_addon>" "${CMAKE_BINARY_DIR}/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll"
		COMMENT "Staging UNI2-IM add-on into dist/Uni2-ModSprites-Addon"
	)
endif()

# ---------------------------------------------------------------------------
# Optional Lua automation (sandboxed Lua 5.4; never required by the editor).
# ---------------------------------------------------------------------------
if(UNI2_SPRITE_ENABLE_LUA)
	set(SPRITE_LUA_SOURCES
		third_party/lua/src/lapi.c
		third_party/lua/src/lauxlib.c
		third_party/lua/src/lbaselib.c
		third_party/lua/src/lcode.c
		third_party/lua/src/lctype.c
		third_party/lua/src/ldebug.c
		third_party/lua/src/ldo.c
		third_party/lua/src/ldump.c
		third_party/lua/src/lfunc.c
		third_party/lua/src/lgc.c
		third_party/lua/src/llex.c
		third_party/lua/src/lmathlib.c
		third_party/lua/src/lmem.c
		third_party/lua/src/lobject.c
		third_party/lua/src/lopcodes.c
		third_party/lua/src/lparser.c
		third_party/lua/src/lstate.c
		third_party/lua/src/lstring.c
		third_party/lua/src/lstrlib.c
		third_party/lua/src/ltable.c
		third_party/lua/src/ltablib.c
		third_party/lua/src/ltm.c
		third_party/lua/src/lundump.c
		third_party/lua/src/lutf8lib.c
		third_party/lua/src/lvm.c
		third_party/lua/src/lzio.c
	)
	set_source_files_properties(${SPRITE_LUA_SOURCES} PROPERTIES LANGUAGE CXX)
	add_library(sprite_lua_vm STATIC ${SPRITE_LUA_SOURCES})
	target_include_directories(sprite_lua_vm PUBLIC third_party/lua/src)
	if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
		target_compile_options(sprite_lua_vm PRIVATE -w)
	endif()

	add_library(sprite_lua STATIC src/lua/src/LuaAutomation.cpp)
	target_include_directories(sprite_lua PUBLIC src/lua/include)
	target_link_libraries(sprite_lua PUBLIC sprite_project PRIVATE sprite_lua_vm)
	sprite_enable_warnings(sprite_lua)
endif()

# ---------------------------------------------------------------------------
# Editor model: shared by CLI tests and both desktop frontends.
# ---------------------------------------------------------------------------
add_library(sprite_editor_model STATIC src/editor/src/EditorModel.cpp)
target_include_directories(sprite_editor_model PUBLIC src/editor/include)
target_link_libraries(sprite_editor_model PUBLIC sprite_integration)
sprite_enable_warnings(sprite_editor_model)

# ---------------------------------------------------------------------------
# MCP servers: headless JSON-RPC tools over the same core as the editor/CLI.
# ---------------------------------------------------------------------------
set(SPRITE_MCP_SOURCES
	src/mcp/src/JsonWrite.cpp
	src/mcp/src/ToolRegistry.cpp
	src/mcp/src/ProjectTools.cpp
	src/mcp/src/FormatTools.cpp
	src/mcp/src/SpriteTools.cpp
	src/mcp/src/AnimationTools.cpp
	src/mcp/src/PaletteTools.cpp
	src/mcp/src/ReconstructionTools.cpp
	src/mcp/src/CharacterTools.cpp
	src/mcp/src/VariationTools.cpp
	src/mcp/src/BundlesTools.cpp
	src/mcp/src/ScriptTools.cpp
	src/mcp/src/KnowledgeTools.cpp
	src/mcp/src/McpServer.cpp
)
add_library(sprite_mcp STATIC ${SPRITE_MCP_SOURCES})
target_include_directories(sprite_mcp PUBLIC src/mcp/src)
target_link_libraries(sprite_mcp PUBLIC sprite_integration sprite_bundles sprite_diagnostics)
if(UNI2_SPRITE_ENABLE_LUA)
	target_link_libraries(sprite_mcp PUBLIC sprite_lua)
	target_compile_definitions(sprite_mcp PUBLIC UNI2_SPRITE_HAVE_LUA=1)
endif()
sprite_enable_warnings(sprite_mcp)

add_executable(uni2-mcp src/mcp/src/main.cpp)
target_link_libraries(uni2-mcp PRIVATE sprite_mcp)
sprite_enable_warnings(uni2-mcp)
set(UNI2_MCP_DOMAIN_TARGETS)
foreach(mcp_domain projects formats sprites animations palettes reconstruction characters variations bundles scripts knowledge)
	add_executable(uni2-mcp-${mcp_domain} src/mcp/src/main.cpp)
	target_link_libraries(uni2-mcp-${mcp_domain} PRIVATE sprite_mcp)
	target_compile_definitions(uni2-mcp-${mcp_domain} PRIVATE UNI2_MCP_DEFAULT_DOMAIN="${mcp_domain}")
	sprite_enable_warnings(uni2-mcp-${mcp_domain})
	list(APPEND UNI2_MCP_DOMAIN_TARGETS uni2-mcp-${mcp_domain})
endforeach()

# ---------------------------------------------------------------------------
# Command-line tool.
# ---------------------------------------------------------------------------
add_executable(uni2-sprite src/cli/main.cpp)
target_link_libraries(uni2-sprite PRIVATE
	sprite_core sprite_formats sprite_image sprite_extraction
	sprite_reconstruction sprite_project sprite_integration sprite_bundles sprite_diagnostics sprite_editor_model
)
if(UNI2_SPRITE_ENABLE_LUA)
	target_link_libraries(uni2-sprite PRIVATE sprite_lua)
	target_compile_definitions(uni2-sprite PRIVATE UNI2_SPRITE_HAVE_LUA=1)
endif()
sprite_enable_warnings(uni2-sprite)

# ---------------------------------------------------------------------------
# Automated per-character compatibility audit (headless; reads a folder of
# original chrNNN files and writes a disposable project per character).
# ---------------------------------------------------------------------------
add_executable(uni2-sprite-audit src/cli/audit.cpp)
target_link_libraries(uni2-sprite-audit PRIVATE
	sprite_core sprite_formats sprite_image sprite_extraction
	sprite_reconstruction sprite_project sprite_integration
)
sprite_enable_warnings(uni2-sprite-audit)

# ---------------------------------------------------------------------------
# Desktop frontends: GTK 3 on Linux, Win32/GDI on Windows.
# ---------------------------------------------------------------------------
if(UNI2_SPRITE_BUILD_GUI)
	if(WIN32)
		add_executable(uni2-sprite-editor WIN32 src/editor/src/Win32Editor.cpp src/editor/src/UiText.cpp)
		target_link_libraries(uni2-sprite-editor PRIVATE sprite_editor_model gdi32 comctl32 comdlg32 ole32 shell32 uuid)
		sprite_enable_warnings(uni2-sprite-editor)
	elseif(UNIX)
		find_package(PkgConfig QUIET)
		if(PkgConfig_FOUND)
			pkg_check_modules(GTK3 IMPORTED_TARGET gtk+-3.0)
		endif()
		if(TARGET PkgConfig::GTK3)
			add_executable(uni2-sprite-editor src/editor/src/GtkEditor.cpp src/editor/src/UiText.cpp)
			target_link_libraries(uni2-sprite-editor PRIVATE sprite_editor_model PkgConfig::GTK3)
			sprite_enable_warnings(uni2-sprite-editor)
		else()
			message(WARNING "GTK 3 development files were not found; the uni2-sprite-editor desktop frontend is skipped. The CLI target uni2-sprite is still built.")
		endif()
	else()
		message(STATUS "No desktop frontend configured for this platform; building CLI and libraries only.")
	endif()
endif()

# ---------------------------------------------------------------------------
# Tests (not built when cross-compiling).
# ---------------------------------------------------------------------------
if(UNI2_SPRITE_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
	enable_testing()
	add_executable(uni2_sprite_tests tests/unit/unit_tests.cpp)
	target_include_directories(uni2_sprite_tests PRIVATE tests src)
	target_link_libraries(uni2_sprite_tests PRIVATE
		sprite_core sprite_formats sprite_image sprite_extraction
		sprite_reconstruction sprite_project sprite_integration sprite_bundles sprite_diagnostics sprite_editor_model
		sprite_addon_core
	)
	if(UNI2_SPRITE_ENABLE_LUA)
		target_link_libraries(uni2_sprite_tests PRIVATE sprite_lua)
		target_include_directories(uni2_sprite_tests PRIVATE third_party/lua/src)
		target_compile_definitions(uni2_sprite_tests PRIVATE UNI2_SPRITE_HAVE_LUA=1)
	endif()
	sprite_enable_warnings(uni2_sprite_tests)
	add_test(NAME unit COMMAND uni2_sprite_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

	add_executable(uni2_sprite_integration_tests tests/integration/integration_tests.cpp)
	target_include_directories(uni2_sprite_integration_tests PRIVATE tests src)
	target_link_libraries(uni2_sprite_integration_tests PRIVATE
		sprite_core sprite_formats sprite_image sprite_extraction
		sprite_reconstruction sprite_project sprite_integration sprite_bundles sprite_diagnostics sprite_editor_model
	)
	if(UNI2_SPRITE_ENABLE_LUA)
		target_link_libraries(uni2_sprite_integration_tests PRIVATE sprite_lua)
		target_compile_definitions(uni2_sprite_integration_tests PRIVATE UNI2_SPRITE_HAVE_LUA=1)
	endif()
	sprite_enable_warnings(uni2_sprite_integration_tests)
	add_test(NAME integration COMMAND uni2_sprite_integration_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

	add_executable(uni2_sprite_mcp_tests tests/integration/mcp_tests.cpp)
	target_include_directories(uni2_sprite_mcp_tests PRIVATE tests src)
	target_compile_definitions(uni2_sprite_mcp_tests PRIVATE
		UNI2_SPRITE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/synthetic")
	target_link_libraries(uni2_sprite_mcp_tests PRIVATE sprite_mcp)
	sprite_enable_warnings(uni2_sprite_mcp_tests)
	add_test(NAME mcp COMMAND uni2_sprite_mcp_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

# ---------------------------------------------------------------------------
# Mod assembly: stage the native UNI2-IM add-on (API v7) and validated Type B
# packages from inbox/ into a Mod folder / zip. The add-on DLL is built by the
# uni2_modsprites_addon target on 32-bit Windows (x86); tools/build_mod.ps1
# automates the Windows build, verification and assembly.
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
	set(UNI2_MOD_INBOX "${CMAKE_SOURCE_DIR}/inbox" CACHE PATH "Folder watched for Type B variation packages")
	set(UNI2_MOD_OUTPUT "${CMAKE_BINARY_DIR}/mod/Uni2-ModSprites-Addon" CACHE PATH "Assembled Mod output folder")
	set(UNI2_MOD_VARIANTS "" CACHE STRING "Optional extra package/variants path passed to assemble_mod.py --variants")
	set(UNI2_MOD_ADDON_DIR "" CACHE PATH "Directory containing staged addon.ini, menu.lua and Uni2ModSpritesAddon.dll")
	option(UNI2_MOD_OVERWRITE "Replace variations already present in the Mod output" OFF)
	set(UNI2_MOD_ARGS
		--repo ${CMAKE_SOURCE_DIR}
		--inbox ${UNI2_MOD_INBOX}
		--out ${UNI2_MOD_OUTPUT}
		--zip ${UNI2_MOD_OUTPUT}.zip
		--cli $<TARGET_FILE:uni2-sprite>
	)
	set(UNI2_MOD_DEPS uni2-sprite)
	if(TARGET uni2_modsprites_addon)
		list(APPEND UNI2_MOD_ARGS --addon-dir ${CMAKE_BINARY_DIR}/dist/Uni2-ModSprites-Addon)
		list(APPEND UNI2_MOD_DEPS uni2_modsprites_addon)
	elseif(UNI2_MOD_ADDON_DIR)
		list(APPEND UNI2_MOD_ARGS --addon-dir ${UNI2_MOD_ADDON_DIR})
	endif()
	if(UNI2_MOD_VARIANTS)
		list(APPEND UNI2_MOD_ARGS --variants ${UNI2_MOD_VARIANTS})
	endif()
	if(UNI2_MOD_OVERWRITE)
		list(APPEND UNI2_MOD_ARGS --overwrite)
	endif()
	add_custom_target(uni2-mod
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/assemble_mod.py ${UNI2_MOD_ARGS}
		DEPENDS ${UNI2_MOD_DEPS}
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		COMMENT "Assembling Uni2-ModSprites-Addon Mod from add-on and packages"
		USES_TERMINAL
	)
else()
	message(STATUS "Python 3 not found; the uni2-mod target is skipped (tools/assemble_mod.py can still be run manually)")
endif()

install(TARGETS uni2-sprite uni2-sprite-audit uni2-mcp ${UNI2_MCP_DOMAIN_TARGETS} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(TARGET uni2-sprite-editor)
	install(TARGETS uni2-sprite-editor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
