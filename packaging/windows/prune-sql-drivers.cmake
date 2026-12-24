# CPack runs this on its own staging folder. A plain `cmake --install` does not,
# because its prefix may be a Qt folder whose drivers are not ours to delete.
# Lane only opens SQLite; the other drivers need client libraries we do not ship.
if(NOT CPACK_TEMPORARY_DIRECTORY)
    message(FATAL_ERROR "prune-sql-drivers.cmake is run by cpack only")
endif()
file(GLOB_RECURSE drivers "${CPACK_TEMPORARY_DIRECTORY}/qsql*.dll")
list(FILTER drivers EXCLUDE REGEX "/qsqlited?\\.dll$")
if(drivers)
    file(REMOVE ${drivers})
endif()
