AC_PREREQ([2.69])
AC_INIT([bfmem], [1.0.0], [bugs@bfmem.org])
AC_CONFIG_SRCDIR([bfmem.c])
AC_CONFIG_HEADERS([config.h])
AM_INIT_AUTOMAKE([1.11 foreign subdir-objects -Wall -Werror])
# Checks for programs
AC_PROG_CC
AM_PROG_AS
AC_PROG_RANLIB
# Ensure freestanding flags are evaluated if required
AC_ARG_ENABLE([freestanding],
[AS_HELP_STRING([--enable-freestanding], [Build in pure freestanding mode
without libc dependencies])],
[enable_freestanding=$enableval],
[enable_freestanding=yes])
AS_IF([test "x$enable_freestanding" = xyes], [
CFLAGS="$CFLAGS -ffreestanding -Wall -Wextra -O3 -std=c11"
])
AC_CONFIG_FILES([Makefile])
AC_OUTPUT
