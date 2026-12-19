execute_process(COMMAND git rev-parse --short=12 HEAD OUTPUT_VARIABLE REV OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT REV MATCHES "^[0-9a-f]+$")
 set(REV "unknown")
else()
 execute_process(COMMAND git status --porcelain --untracked-files=no OUTPUT_VARIABLE MODS)
 if(MODS)
  string(APPEND REV " (modified)")
 endif()
endif()
string(TIMESTAMP DAY "%Y-%m-%d UTC" UTC)
file(CONFIGURE OUTPUT "${OUT}" CONTENT [=[
#define APP_VERSION "@VERSION@-dev@SUFFIX@"
#define APP_REV "@REV@"
#define APP_DATE "@DAY@"
]=] @ONLY)
