cmake_minimum_required(VERSION 3.19)
project(OpenParEMg LANGUAGES C CXX Fortran)

set(CMAKE_VERBOSE_MAKEFILE 1)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_C_STANDARD 11)

# for leak detection
#add_compile_options(-fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer)
#add_link_options(-fsanitize=address -fsanitize=undefined)

add_compile_options (-DHAS_GUI -DHAS_MPI)




if(MINGW)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/win32_compat.h" [=[
#ifndef WIN32_COMPAT_H
#define WIN32_COMPAT_H

#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#ifndef CMPLX
#define CMPLX(x, y) __builtin_complex((double)(x), (double)(y))
#define CMPLXF(x, y) __builtin_complex((float)(x), (float)(y))
#define CMPLXL(x, y) __builtin_complex((long double)(x), (long double)(y))
#endif

static inline ssize_t getline(char **lineptr, size_t *n, FILE *stream) {
    if (!lineptr || !n || !stream) { errno = EINVAL; return -1; }
    size_t pos = 0;
    int c = fgetc(stream);
    if (c == EOF) return -1;
    if (!*lineptr) {
        *n = 128;
        *lineptr = (char *)malloc(*n);
        if (!*lineptr) return -1;
    }
    while (c != EOF) {
        if (pos + 1 >= *n) {
            size_t new_size = *n * 2;
            char *new_ptr = (char *)realloc(*lineptr, new_size);
            if (!new_ptr) return -1;
            *lineptr = new_ptr;
            *n = new_size;
        }
        (*lineptr)[pos++] = (char)c;
        if (c == '\n') break;
        c = fgetc(stream);
    }
    (*lineptr)[pos] = '\0';
    return (ssize_t)pos;
}

#endif
]=])
    add_compile_definitions(
        _USE_MATH_DEFINES
        ffs=__builtin_ffs
        ffsl=__builtin_ffsl
        ffsll=__builtin_ffsll
    )
    include_directories("${CMAKE_CURRENT_BINARY_DIR}")
    add_compile_options(-include "${CMAKE_CURRENT_BINARY_DIR}/win32_compat.h")
endif()






find_package(Qt6 6.11 REQUIRED COMPONENTS Core Widgets Svg Concurrent)
find_package(OpenGL REQUIRED) #except QOpenGLWidget, which is handled separately below (include and lib)
find_package(MPI REQUIRED COMPONENTS CXX)
find_package(MPI REQUIRED COMPONENTS C CXX Fortran)


include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/QtOpenGLWidgets
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/OpenParEM3D
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../lib
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/OpenParEMCommon
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/opencascade
    /usr/lib/gcc/x86_64-linux-gnu/9/include
    /usr/include/GL
)

# Open CASCADE Technology
set (OpenCASCADE_DIR ../../lib/cmake/opencascade)
find_package(OpenCASCADE REQUIRED)
if(OpenCASCADE_FOUND)
  message (STATUS "Using OpenCASCADE from \"${OpenCASCADE_DIR}\"" )
  INCLUDE_DIRECTORIES(${OpenCASCADE_INCLUDE_DIR})
  LINK_DIRECTORIES(${OpenCASCADE_LIBRARY_DIR})
else()
  message(WARNING "Could not find OpenCASCADE, please set OpenCASCADE_DIR variable." )
  set(OCCT_LIBRARY_DIR)
  set(OCCT_BIN_DIR)
endif()

set(OpenCASCADE_LIBS TKOpenGl TKV3d TKHLR TKMesh TKService TKShHealing TKPrim TKTopAlgo TKGeomAlgo TKBRep TKDESTEP TKGeomBase TKG3d TKG2d TKMath TKernel)

qt_standard_project_setup()

qt_add_executable(OpenParEMg
    WIN32 MACOSX_BUNDLE
    OpenParEMg.cpp
    OPEMg.cpp
    OPEMg.h
    OPEMg.ui
    ../OpenParEM3D/project.c
    ../OpenParEM3D/project.h
    ../OpenParEMCommon/prefix.c
    ../OpenParEMCommon/prefix.h

    MeshOptions.h MeshOptions.cpp MeshOptions.ui

    SimulateOptions.h SimulateOptions.cpp SimulateOptions.ui
    license.h license.cpp license.ui
    ../OpenParEMCommon/LICENSE
    CustomLineEdit.h
    FrequencyPlanG.h FrequencyPlanG.cpp FrequencyPlanG.ui
    FrequencyView.h FrequencyView.cpp FrequencyView.ui
    ../OpenParEMCommon/frequencyPlan.hpp
    ../OpenParEMCommon/frequencyPlan.cpp
    Refinement.h Refinement.cpp Refinement.ui
    Materials.h Materials.cpp Materials.ui
    ../OpenParEMCommon/OpenParEMmaterials.cpp ../OpenParEMCommon/OpenParEMmaterials.hpp
    ../OpenParEMCommon/misc.cpp ../OpenParEMCommon/misc.hpp
    ../OpenParEMCommon/keywordPair.cpp ../OpenParEMCommon/keywordPair.hpp
    ../OpenParEMCommon/fem.cpp ../OpenParEMCommon/fem.hpp
    ../OpenParEMCommon/jobrelated.cpp ../OpenParEMCommon/jobrelated.hpp
    ../OpenParEMCommon/commandLine.cpp ../OpenParEMCommon/commandLine.hpp
    CustomOpenGLWidget.h CustomOpenGLWidget.cpp
    ../OpenParEMCommon/path.cpp ../OpenParEMCommon/path.hpp
    ../OpenParEM3D/port.cpp ../OpenParEM3D/port.hpp
    ../OpenParEMCommon/Zsolve.c ../OpenParEMCommon/Zsolve.h
    ../OpenParEMCommon/sourcefile.cpp ../OpenParEMCommon/sourcefile.hpp
    ../OpenParEM3D/pattern.cpp ../OpenParEM3D/pattern.hpp
    ../OpenParEM3D/fileCleanup.hpp ../OpenParEM3D/fileCleanup.cpp
    ../OpenParEMCommon/mesh.cpp ../OpenParEMCommon/mesh.hpp

    CustomComboBox.h

    OcctQtTools.h
    CustomTreeWidgetItem.h
    MaterialSelection.h MaterialSelection.cpp MaterialSelection.ui
    RectangleSelector.h
    ItemTracking.h
    about.h about.cpp about.ui
    CustomSpinBox.h
    logo.qrc
    Relay.h Relay.cpp
    PolygonSelection.h PolygonSelection.cpp

    LengthInputForm.h LengthInputForm.cpp LengthInputForm.ui
    Polywire.h Polywire.cpp
    RectangleEditForm.h RectangleEditForm.cpp RectangleEditForm.ui
    OPEM_process.h OPEM_process.cpp
    PolycircleEditForm.h PolycircleEditForm.cpp PolycircleEditForm.ui
    RotateInputForm.h RotateInputForm.cpp RotateInputForm.ui
    VectorInputForm.h VectorInputForm.cpp VectorInputForm.ui
    LineEditForm.h LineEditForm.cpp LineEditForm.ui
    ObjectCounts.h
    DrawingPreferences.h DrawingPreferences.cpp DrawingPreferences.ui
    CustomTreeWidgetItem.cpp
    AntennaForm.h AntennaForm.cpp AntennaForm.ui

    SportNumbers.h SportNumbers.cpp
    MeasureDistanceForm.h MeasureDistanceForm.cpp MeasureDistanceForm.ui
    Macro.h Macro.cpp
    Configuration.h Configuration.cpp
    icons.qrc
)



if(NOT DEFINED LIB_EXT)
    if(WIN32)
        set(LIB_EXT ".a")
    else()
        set(LIB_EXT ".so") # Or set to ".a" if Linux also uses static builds
    endif()
endif()

set(CUSTOM_SOLVER_LIBS
    mfem
    # SLEPc
    slepceps slepclme slepcmfn slepcnep slepcpep slepcsvd slepcsys
    # PETSc
    petsctao petscts petscsnes petscksp petscdm petscmat petscvec petscml petscsys
    # HYPRE
    HYPRE
    # MUMPS
    cmumps dmumps smumps zmumps mumps_common pord
    # ScaLAPACK
    scalapack
    # SCOTCH / PT-SCOTCH / METIS
    ptesmumps ptscotch ptscotcherr ptscotcherrexit ptscotchparmetisv3
    esmumps scotch scotcherr scotcherrexit scotchmetisv3 scotchmetisv5
    metis
    # BLAS / LAPACK
    flapack fblas
)

if(WIN32)
    enable_language(RC)
    target_sources(OpenParEMg PRIVATE images/logo2.rc)
endif()


# 1. Try standard import/static libraries first (.dll.a, .lib, .a, .so)
find_library(GMSH_LIBRARY
    NAMES gmsh libgmsh
    PATHS "${CMAKE_CURRENT_SOURCE_DIR}/../../lib" "${CMAKE_CURRENT_SOURCE_DIR}/../../bin"
    NO_DEFAULT_PATH
)

# 2. On Windows/MSYS2, if only gmsh.dll (or libgmsh.dll) exists without a .dll.a/.lib, locate the DLL directly
if(NOT GMSH_LIBRARY AND WIN32)
    find_file(GMSH_LIBRARY
        NAMES gmsh.dll libgmsh.dll
        PATHS "${CMAKE_CURRENT_SOURCE_DIR}/../../bin" "${CMAKE_CURRENT_SOURCE_DIR}/../../lib"
        NO_DEFAULT_PATH
    )
endif()

if(GMSH_LIBRARY)
    add_library(gmsh UNKNOWN IMPORTED)
    set_target_properties(gmsh PROPERTIES
        IMPORTED_LOCATION "${GMSH_LIBRARY}"
    )
else()
    message(FATAL_ERROR "Could not find Gmsh library or DLL in ${CMAKE_INSTALL_PREFIX}/lib or bin")
endif()






set(ACTIVE_SOLVER_LIBS "")

foreach(LIB_NAME IN LISTS CUSTOM_SOLVER_LIBS)
    set(LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../lib/lib${LIB_NAME}${LIB_EXT}")
    
    # Fallback: if .so isn't found on Linux, check if a .a static version exists
    if(NOT EXISTS "${LIB_PATH}" AND EXISTS "${CMAKE_INSTALL_PREFIX}/lib/lib${LIB_NAME}.a")
        set(LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../lib/lib${LIB_NAME}.a")
    endif()

    if(EXISTS "${LIB_PATH}")
        add_library(${LIB_NAME} UNKNOWN IMPORTED)
        set_target_properties(${LIB_NAME} PROPERTIES
            IMPORTED_LOCATION "${LIB_PATH}"
        )
        list(APPEND ACTIVE_SOLVER_LIBS ${LIB_NAME})
    endif()
endforeach()


# Select MPI implementation (default: OpenMPI)
#
#set(MPI_IMPLEMENTATION "OpenMPI" CACHE STRING "MPI implementation to use")
#
#if(MPI_IMPLEMENTATION STREQUAL "OpenMPI")
#    set(MPI_LIBS mpi_mpifh mpi mpi_usempif08 mpi_usempi_ignore_tkr)
#
#elseif(MPI_IMPLEMENTATION STREQUAL "MPICH")
#    set(MPI_LIBS mpi mpich mpicxx mpichcxx mpifort mpichf90 fmpich)
#else()
#    message(FATAL_ERROR "Unsupported MPI implementation: ${MPI_IMPLEMENTATION}")
#endif()
#
#message(STATUS "MPI implementation: ${MPI_IMPLEMENTATION}")
#message(STATUS "MPI libraries: ${MPI_LIBS}")

# Make sure Qt6 is found via its CMake config so static Windows/Linux system libs are pulled in
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Svg Concurrent OpenGLWidgets)

target_link_libraries(OpenParEMg
    PRIVATE
        # 1. Qt6 Targets (Modern CMake targets handle static transitive dependencies)
        Qt6::Core
        Qt6::Widgets
        Qt6::Svg
        Qt6::Concurrent
        Qt6::OpenGLWidgets

        # 2. CAD / Meshing / High-level FEM
        ${OpenCASCADE_LIBS}
        gmsh
        mfem

        # 3. SLEPc (depends on PETSc)
        slepceps
        slepclme
        slepcmfn
        slepcnep
        slepcpep
        slepcsvd
        slepcsys

        # 4. PETSc (ordered highest-level solver to lowest-level sys)
        petsctao
        petscts
        petscsnes
        petscksp
        petscdm
        petscmat
        petscvec
        petscml
        petscsys

        # 5. Preconditioners & Sparse Direct Solvers (used by PETSc/MFEM)
        HYPRE
        cmumps
        dmumps
        smumps
        zmumps
        mumps_common
        pord

        # 6. Distributed Dense Linear Algebra & Graph Partitioning
        scalapack
        ptesmumps
        ptscotchparmetisv3
        ptscotch
        ptscotcherr
        ptscotcherrexit
        esmumps
        scotchmetisv3
        scotchmetisv5
        scotch
        scotcherr
        scotcherrexit
        metis

        # 7. Base BLAS / LAPACK
        flapack
        fblas

        # 8. MPI & Runtime
        MPI::MPI_CXX
        MPI::MPI_Fortran
)

if(WIN32)
    target_link_libraries(OpenParEMg PRIVATE
        opengl32
        gdi32
        user32
        ws2_32      # Required by PETSc/HYPRE/MPI sockets on Windows
        advapi32    # Required by PETSc system calls on Windows
        shell32
        ole32
        uuid
        gfortran    # Required because fblas, flapack, MUMPS, and ScaLAPACK are Fortran
        quadmath
    )
elseif(UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_link_libraries(OpenParEMg PRIVATE
        ${X11_LIBRARIES}
        gfortran
        m
        dl
        pthread
    )
endif()


include(GNUInstallDirs)

qt_add_resources(app_resources logo.qrc icons.qrc)
target_sources(OpenParEMg PRIVATE ${app_resources})


install(TARGETS OpenParEMg
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Skip windeployqt if Qt6Core.dll is already in the install bin directory
if(WIN32 AND NOT EXISTS "${CMAKE_INSTALL_PREFIX}/bin/Qt6Core.dll")
    qt_generate_deploy_app_script(
        TARGET OpenParEMg
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endif()


