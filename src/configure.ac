AC_PREREQ([2.69])
AC_INIT([OpenParEM], [2.0], [support@openparem.org])
AM_INIT_AUTOMAKE([-Wall foreign])
AC_CONFIG_SRCDIR([OpenParEMCommon/path.cpp])
AC_CONFIG_HEADERS([OpenParEMCommon/config.h])
AC_PROG_RANLIB()
AM_PROG_AR()
AC_CANONICAL_HOST

# Compile with MPI
AC_DEFINE_UNQUOTED([HAS_MPI], [1], [Set to 1 for MPI])

# Checks for programs.
AC_PROG_CXX(mpicxx)
AC_PROG_CC(mpicc)
AC_PROG_INSTALL

# environment variable for the current working directory
AC_ARG_VAR(PWD,[current working directory])


# add CMPLX for Windows
case "$host_os" in
  *mingw* | *msys*)
    cat << 'EOF' > win32_compat.h
#ifndef WIN32_COMPAT_H
#define WIN32_COMPAT_H
#ifndef CMPLX
#define CMPLX(x, y) __builtin_complex((double)(x), (double)(y))
#define CMPLXF(x, y) __builtin_complex((float)(x), (float)(y))
#define CMPLXL(x, y) __builtin_complex((long double)(x), (long double)(y))
#endif
#endif
EOF
    CPPFLAGS="$CPPFLAGS -D_USE_MATH_DEFINES -Dffs=__builtin_ffs -Dffsl=__builtin_ffsl -Dffsll=__builtin_ffsll -include $PWD/win32_compat.h"
    ;;
esac


# add getline for Windows
case "$host_os" in
  *mingw* | *msys*)
    cat << 'EOF' > win32_compat.h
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
    if (!lineptr || !n || !stream) {
        errno = EINVAL;
        return -1;
    }
    if (*lineptr == NULL || *n == 0) {
        *n = 128;
        *lineptr = (char *)malloc(*n);
        if (!*lineptr) return -1;
    }
    size_t pos = 0;
    int c;
    while ((c = fgetc(stream)) != EOF) {
        if (pos + 1 >= *n) {
            size_t new_size = *n * 2;
            char *new_ptr = (char *)realloc(*lineptr, new_size);
            if (!new_ptr) return -1;
            *lineptr = new_ptr;
            *n = new_size;
        }
        *(*lineptr + pos++) = (char)c;
        if (c == '\n') break;
    }
    if (pos == 0 && c == EOF) return -1;
    *(*lineptr + pos) = '\0';
    return (ssize_t)pos;
}

#endif
EOF
    CPPFLAGS="$CPPFLAGS -D_USE_MATH_DEFINES -Dffs=__builtin_ffs -Dffsl=__builtin_ffsl -Dffsll=__builtin_ffsll -include $PWD/win32_compat.h"
    ;;
esac



# Checks for libraries.

AC_LANG([C])

case "$host_os" in
  *mingw* | *msys* | *cygwin*)
    # Windows UCRT/MSVCRT provides standard C functions without a separate libc
    ;;
  *)

   AC_CHECK_LIB([c], [malloc], ,AC_MSG_ERROR([cannot link to libc; check config.log]))
   AC_CHECK_LIB([m], [cos], ,AC_MSG_ERROR([cannot link to libm; check config.log]))
   AC_CHECK_LIB([quadmath], [acosq], ,AC_MSG_ERROR([cannot link to libquadmath; check config.log]))
   AC_CHECK_LIB([rt], [clock_getres], ,AC_MSG_ERROR([cannot link to librt; check config.log]))
   AC_CHECK_LIB([pthread], [pthread_mutex_init], ,AC_MSG_ERROR([cannot link to libpthread; check config.log]))
   AC_CHECK_LIB([dl], [dlvsym], ,AC_MSG_ERROR([cannot link to libdl; check config.log]))
   ;;
esac


# Paths
#LDFLAGS="$LDFLAGS -L${prefix}/lib -L/usr/lib/x86_64-linux-gnu"
LDFLAGS="$LDFLAGS -L${prefix}/lib -L${prefix}/lib64"
CXXFLAGS="$CXXFLAGS -DHAS_MPI -I${prefix}/include" 
CFLAGS="$CFLAGS -DHAS_MPI -I${prefix}/include"


case "$host_os" in
  *mingw* | *msys* | *cygwin*)
    # Using MSMPI
    ;;
  *)



AC_CHECK_LIB([util], [openpty], ,AC_MSG_ERROR([cannot link to libutil; check config.log]))


# OpenMPI

have_open_pal=yes
AC_CHECK_LIB([open-pal], [opal_event_alloc], , [have_open_pal=no])
have_open_rte=yes
AC_CHECK_LIB([open-rte], [orte_util_print_name_args], , [have_open_rte=no])

have_mpi=yes
AC_CHECK_LIB([mpi], [MPI_Init], , [have_mpi=no])
have_mpifh=yes
AC_CHECK_LIB([mpi_mpifh], [mpi_init_], , [have_mpifh=no])
have_mpi_usempif08=yes
AC_CHECK_LIB([mpi_usempif08], [mpi_init_], , [have_mpi_usempif08=no])
have_mpi_usempi_ignore_tkr=yes
AC_CHECK_LIB([mpi_usempi_ignore_tkr], [mpi_init_], , [have_mpi_usempi_ignore_tkr=no])

have_openmpi=yes
if test "$have_open_pal" = "no"; then
   have_openmpi=no
fi
if test "$have_open_rte" = "no"; then
   have_openmpi=no
fi
if test "$have_mpi" = "no"; then
   have_openmpi=no
fi
if test "$have_mpifh" = "no"; then
   have_openmpi=no
fi
if test "$have_mpi_usempif08" = "no"; then
   have_openmpi=no
fi
if test "$have_mpi_usempi_ignore_tkr" = "no"; then
   have_openmpi=no
fi


# MPICH

# Check C library variants
#AC_CHECK_LIB([mpi], [MPI_Init], [have_mpi=yes], [have_mpi=no])
have_mpich=yes
AC_CHECK_LIB([mpich], [MPI_Init], , [have_mpich=no])

# Check C++ library variants
have_mpicxx=yes
AC_CHECK_LIB([mpicxx], [MPI_Init], , [have_mpicxx=no])
have_mpichcxx=yes
AC_CHECK_LIB([mpichcxx], [MPI_Init], , [have_mpichcxx=no])

# Check Fortran libraries
have_mpifort=yes
AC_CHECK_LIB([mpifort], [MPI_Init], , [have_mpifort=no])
have_mpichf90=yes
AC_CHECK_LIB([mpichf90], [MPI_Init], , [have_mpichf90=no])
have_fmpich=yes
AC_CHECK_LIB([fmpich], [MPI_Init], , [have_fmpich=no])

have_mpich=yes
if test "$have_mpi" = "no"; then
   have_mpich=no
fi
if test "$have_mpich" = "no"; then
   have_mpich=no
fi
if test "$have_mpicxx" = "no"; then
   have_mpich=no
fi
if test "$have_mpichcxx" = "no"; then
   have_mpich=no
fi
if test "$have_mpifort" = "no"; then
   have_mpich=no
fi
if test "$have_mpichf90" = "no"; then
   have_mpich=no
fi
if test "$have_fmpich" = "no"; then
   have_mpich=no
fi

if test "$have_openmpi" = "no" && test "$have_mpich" = "no"; then
   AC_MSG_ERROR([cannot find OpenMPI or MPICH library; check config.log])
fi

   ;;
esac


AC_CHECK_LIB([metis], [METIS_PartGraphKway], ,AC_MSG_ERROR([cannot link to libmetis; check config.log]))
AC_CHECK_LIB([HYPRE], [hypre_ParCSRMatrixCreate], ,AC_MSG_ERROR([cannot link to libHYPRE; check config.log]))

AC_CHECK_LIB([gfortran], [_gfortran_rand], ,AC_MSG_ERROR([cannot link to libgfortran; check config.log]))

AC_LANG([C++])
LIBS="$LIBS -lstdc++"
AC_RUN_IFELSE([AC_LANG_PROGRAM([[
    using namespace std; ]], [[ double *a=new double ]])],
       [       AC_MSG_RESULT([checking for new in -lstdc++... yes])
               AC_DEFINE_UNQUOTED([HAVE_LIBSTDC__], [1], [Set to 1 when libstdc++ is found])
       ],
       [       AC_MSG_RESULT([checking for new in -lstdc++... no])
               AC_MSG_ERROR([cannot link to libstdc++; check config.log])
       ],
       []
)
AC_LANG([C])

AC_CHECK_LIB([fblas], [cswap_], ,AC_MSG_ERROR([cannot link to libfblas; check config.log]))
AC_CHECK_LIB([flapack], [cungqr_], ,AC_MSG_ERROR([cannot link to libflapack; check config.log]))
AC_CHECK_LIB([scalapack], [pbchkvect], ,AC_MSG_ERROR([cannot link to libscalapack; check config.log]))

AC_CHECK_LIB([scotcherr], [SCOTCH_errorPrint], [], [AC_MSG_ERROR([libscotcherr not found])])
AC_CHECK_LIB([ptscotcherr], [SCOTCH_errorPrint], [], [AC_MSG_ERROR([libptscotcherr not found])])

# Note: Only check scotcherrexit / ptscotcherrexit if your code calls exit-on-error instead of return-on-error,
# otherwise defining duplicate SCOTCH_errorPrint symbols will cause multiple-definition errors.
# AC_CHECK_LIB([scotcherrexit], [SCOTCH_errorPrint])
# AC_CHECK_LIB([ptscotcherrexit], [SCOTCH_errorPrint])

AC_CHECK_LIB([scotch], [SCOTCH_graphInit], [], [AC_MSG_ERROR([libscotch not found])])
AC_CHECK_LIB([ptscotch], [SCOTCH_dgraphInit], [], [AC_MSG_ERROR([libptscotch not found])])
AC_CHECK_LIB([scotchmetisv5], [SCOTCH_METIS_PartGraphKway], [], [AC_MSG_ERROR([libscotchmetisv5 not found])])
AC_CHECK_LIB([ptscotchparmetisv3], [SCOTCH_ParMETIS_V3_PartKway], [], [AC_MSG_ERROR([libptscotchparmetisv3 not found])])






AC_CHECK_LIB([pord], [printFactorMtx], ,AC_MSG_ERROR([cannot link to libpord; check config.log]))
AC_CHECK_LIB([esmumps], [esmumps], ,AC_MSG_ERROR([cannot link to libesmumps; check config.log]))
AC_CHECK_LIB([ptesmumps], [esmumpsv], ,AC_MSG_ERROR([cannot link to libptesmumps; check config.log]))
AC_CHECK_LIB([mumps_common], [mumps_abort_], ,AC_MSG_ERROR([cannot link to libmumps_common; check config.log]))
AC_CHECK_LIB([cmumps], [cmumps_root_solve_], ,AC_MSG_ERROR([cannot link to libcmumps; check config.log]))
AC_CHECK_LIB([dmumps], [dmumps_gather_root_], ,AC_MSG_ERROR([cannot link to libdmumps; check config.log]))
AC_CHECK_LIB([smumps], [smumps_gather_root_], ,AC_MSG_ERROR([cannot link to libsmumps; check config.log]))
AC_CHECK_LIB([zmumps], [zmumps_gather_root_], ,AC_MSG_ERROR([cannot link to libzmumps; check config.log]))
AC_CHECK_LIB([petscsys], [PetscObjectComm], ,AC_MSG_ERROR([cannot link to libpetscsys; check config.log]))
AC_CHECK_LIB([petscvec], [vecsum_], ,AC_MSG_ERROR([cannot link to libpetscvec; check config.log]))
AC_CHECK_LIB([petscmat], [matcreateaij_], ,AC_MSG_ERROR([cannot link to libpetscmat; check config.log]))
AC_CHECK_LIB([petscdm], [DMFieldCreateDS], ,AC_MSG_ERROR([cannot link to libpetscdm; check config.log]))
AC_CHECK_LIB([petscksp], [PCFieldSplitSetOffDiagUseAmat], ,AC_MSG_ERROR([cannot link to libpetscksp; check config.log]))
AC_CHECK_LIB([petscsnes], [SNESLineSearchCreate_Shell], ,AC_MSG_ERROR([cannot link to libpetscsnes; check config.log]))
AC_CHECK_LIB([petsctao], [TaoView], ,AC_MSG_ERROR([cannot link to libpetsctao; check config.log]))
AC_CHECK_LIB([petscts], [dmplexlandauijacobian_], ,AC_MSG_ERROR([cannot link to libpetscts; check config.log]))

AC_CHECK_LIB([slepcsys], [SlepcInitialize], ,AC_MSG_ERROR([cannot link to libslepcsys; check config.log]))
AC_CHECK_LIB([slepclme], [LMECreate_Krylov], ,AC_MSG_ERROR([cannot link to libslepclme; check config.log]))
AC_CHECK_LIB([slepceps], [EPSCreate_KrylovSchur], ,AC_MSG_ERROR([cannot link to libslepceps; check config.log]))
AC_CHECK_LIB([slepcmfn], [MFNCreate_Krylov], ,AC_MSG_ERROR([cannot link to libslepcmfn; check config.log]))
AC_CHECK_LIB([slepcpep], [PEPSTOARSetDimensions], ,AC_MSG_ERROR([cannot link to libslepcpep; check config.log]))
AC_CHECK_LIB([slepcnep], [NEPView], ,AC_MSG_ERROR([cannot link to libslepcnep; check config.log]))
AC_CHECK_LIB([slepcsvd], [SVDView], ,AC_MSG_ERROR([cannot link to libslepcsvd; check config.log]))




# 1. SLEPc libraries (checked bottom-up right after PETSc so they sit to the left of -lpetsc*)
#AC_CHECK_LIB([slepcsys], [SlepcInitialize], [], [AC_MSG_ERROR([libslepcsys not found])])
#AC_CHECK_LIB([slepcsvd], [SVDCreate], [], [AC_MSG_ERROR([libslepcsvd not found])])
#AC_CHECK_LIB([slepcmfn], [MFNCreate], [], [AC_MSG_ERROR([libslepcmfn not found])])
#AC_CHECK_LIB([slepclme], [LMECreate], [], [AC_MSG_ERROR([libslepclme not found])])
#AC_CHECK_LIB([slepcpep], [PEPCreate], [], [AC_MSG_ERROR([libslepcpep not found])])
#AC_CHECK_LIB([slepcnep], [NEPCreate], [], [AC_MSG_ERROR([libslepcnep not found])])
#AC_CHECK_LIB([slepceps], [EPSCreate], [], [AC_MSG_ERROR([libslepceps not found])])

# 2. MFEM (checked LAST in C++ mode so -lmfem sits furthest left, ahead of SLEPc, PETSc, and HYPRE)
AC_LANG_PUSH([C++])
AC_CHECK_LIB([mfem], [main], [], [AC_MSG_ERROR([libmfem not found])])
AC_LANG_POP([C++])




#AC_LANG([C++])
#LIBS="$LIBS -lmfem -lHYPRE -lmetis"
#AC_RUN_IFELSE([AC_LANG_PROGRAM([[
#    #include "mfem.hpp"
#    using namespace mfem; ]], [[ HypreParMatrix *mat; ]])],
#       [       AC_MSG_RESULT([checking for HypreParMatrix in -lmfem... yes])
#               AC_DEFINE_UNQUOTED([HAVE_LIBMFEM], [1], [Set to 1 when libmfem is found])
#       ],
#       [       AC_MSG_RESULT([checking for HypreParMatrix in -lmfem... no])
#               AC_MSG_ERROR([cannot link to libmfem; check config.log])
#       ],
#       []
#)
#AC_LANG([C])

AC_LANG([C++])
LDFLAGS="$LDFLAGS -L$PWD/OpenParEMCommon"

case "$host_os" in
  *mingw* | *msys*)
   #LIBS="-lOpenParEMCommon -lpetscsys -lmpi_mpifh -lgfortran -lquadmath $LIBS"
   LIBS="-lOpenParEMCommon -lpetscsys -lgfortran -lquadmath $LIBS"
   ;;
  *)

   #LIBS="-lOpenParEMCommon -lpetscsys -ldl -lmpi_mpifh -lgfortran -lquadmath $LIBS"
   LIBS="-lOpenParEMCommon -lpetscsys -ldl -lgfortran -lquadmath $LIBS"
   ;;
esac

AC_LANG([C])

# Checks for header files.
AC_CHECK_HEADERS([stddef.h stdlib.h unistd.h])

# Checks for typedefs, structures, and compiler characteristics.
AC_CHECK_HEADER_STDBOOL
AC_TYPE_SIZE_T

# Checks for library functions.
AC_FUNC_MALLOC
AC_FUNC_REALLOC
AC_CHECK_FUNCS([pow sqrt getcwd strdup strtoull])

# force use of c++17
m4_include([ax_cxx_compile_stdcxx.m4])
AX_CXX_COMPILE_STDCXX([17],[noext],[mandatory])

AC_CONFIG_FILES([Makefile OpenParEMCommon/Makefile OpenParEM2D/Makefile OpenParEM3D/Makefile builder/Makefile])
AC_OUTPUT
