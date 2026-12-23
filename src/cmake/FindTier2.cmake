if(TARGET tier2_tier2)
    set(Tier2_FOUND TRUE)
    return()
endif()

if(OS_WINDOWS)
    set(TIER2_LIBRARY_NAME tier2.lib)
elseif(OS_LINUX OR OS_MACOS)
    set(TIER2_LIBRARY_NAME tier2.a)
endif()

find_library(TIER2_LIBRARY
    NAMES ${TIER2_LIBRARY_NAME}
    PATHS "${LIBPUBLIC}"
    NO_CACHE
    NO_DEFAULT_PATH
    REQUIRED
)

mark_as_advanced(TIER2_LIBRARY)

add_library(tier2_tier2 STATIC IMPORTED GLOBAL)
add_library(tier2::tier2 ALIAS tier2_tier2)

set_target_properties(tier2_tier2 PROPERTIES
    IMPORTED_LOCATION "${TIER2_LIBRARY}"
)

target_include_directories(tier2_tier2
    INTERFACE
    "${CMAKE_SOURCE_DIR}/public/tier2"
)

target_link_libraries(tier2_tier2
    INTERFACE
    tier1::tier1
)

set(Tier2_FOUND TRUE)
