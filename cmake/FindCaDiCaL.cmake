# --------------------------------------------------------------------------- #
#    CMake find module for CaDiCaL                                            #
#                                                                             #
#    This module finds CaDiCaL include directories and libraries.             #
#    Use it by invoking find_package() with the form:                         #
#                                                                             #
#        find_package(CaDiCaL [REQUIRED])                                     #
#                                                                             #
#    The results are stored in the following variables:                       #
#                                                                             #
#        CaDiCaL_FOUND         - True if headers and library are found        #
#        CaDiCaL_INCLUDE_DIRS  - Include directories                          #
#        CaDiCaL_LIBRARIES     - Libraries to be linked                       #
#                                                                             #
#    This module reads hints about search locations from variables:           #
#                                                                             #
#        CADICAL_ROOT      - Custom path to CaDiCaL                           #
#                                                                             #
#    The following IMPORTED target is also defined:                           #
#                                                                             #
#        CaDiCaL::CaDiCaL                                                     #
#                                                                             #
#    CaDiCaL installs no CMake configuration file. Both an installed one      #
#    (include/cadical.hpp, lib/libcadical) and a source tree built as its     #
#    own configure script does (src/cadical.hpp, build/libcadical.a) are      #
#    found. The library is looked for first next to the header that has been  #
#    found, since with two versions of CaDiCaL on the system (say, one of     #
#    the distribution and one built by hand) the header of the one and the    #
#    library of the other do not link.                                        #
#                                                                             #
#                                Donato Meoli                                 #
#                         Dipartimento di Informatica                         #
#                             Universita' di Pisa                             #
# --------------------------------------------------------------------------- #
include(FindPackageHandleStandardArgs)

# the header is in include/ of an install, in include/cadical/ of the
# packages of some distributions (e.g., Arch), in src/ of a checkout
find_path(CADICAL_INCLUDE_DIR
          NAMES cadical.hpp
          HINTS ${CADICAL_ROOT} ENV CADICAL_ROOT
          PATH_SUFFIXES include include/cadical src
          DOC "CaDiCaL include directory.")

# the prefix of the header, i.e., the parent of include/ or of src/
if (CADICAL_INCLUDE_DIR)
    get_filename_component(_cadical_prefix "${CADICAL_INCLUDE_DIR}" DIRECTORY)
    get_filename_component(_cadical_name "${_cadical_prefix}" NAME)
    if (_cadical_name STREQUAL "include")
        get_filename_component(_cadical_prefix "${_cadical_prefix}" DIRECTORY)
    endif ()
    unset(_cadical_name)
endif ()

find_library(CADICAL_LIBRARY
             NAMES cadical
             HINTS ${_cadical_prefix} ${CADICAL_ROOT} ENV CADICAL_ROOT
             PATH_SUFFIXES lib/${CMAKE_LIBRARY_ARCHITECTURE} lib build
             DOC "CaDiCaL library.")

find_package_handle_standard_args(CaDiCaL
        REQUIRED_VARS CADICAL_LIBRARY CADICAL_INCLUDE_DIR)

if (CaDiCaL_FOUND)
    set(CaDiCaL_INCLUDE_DIRS ${CADICAL_INCLUDE_DIR})
    set(CaDiCaL_LIBRARIES ${CADICAL_LIBRARY})

    if (NOT TARGET CaDiCaL::CaDiCaL)
        add_library(CaDiCaL::CaDiCaL UNKNOWN IMPORTED)
        set_target_properties(CaDiCaL::CaDiCaL PROPERTIES
                IMPORTED_LOCATION "${CADICAL_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${CADICAL_INCLUDE_DIR}")
        # on Windows (MinGW) CaDiCaL reads its memory by the PSAPI
        if (WIN32)
            set_target_properties(CaDiCaL::CaDiCaL PROPERTIES
                    INTERFACE_LINK_LIBRARIES psapi)
        endif ()
    endif ()
endif ()

unset(_cadical_prefix)
mark_as_advanced(CADICAL_INCLUDE_DIR CADICAL_LIBRARY)
