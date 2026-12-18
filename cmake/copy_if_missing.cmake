# cmake -DSOURCE=<file> -DTARGET=<file> -P copy_if_missing.cmake: copies SOURCE to TARGET only when TARGET does not
# exist (a file the player or the developer may edit there, such as gamecontrollerdb.txt).
if(NOT EXISTS "${TARGET}")
  file(COPY_FILE "${SOURCE}" "${TARGET}")
endif()
