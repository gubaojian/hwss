set(JSON_MultipleHeaders OFF)
set(JSON_BuildTests OFF CACHE INTERNAL "")

# add third party library
add_subdirectory(googletest-1.15.2)
add_subdirectory(yyjson-master)

add_subdirectory(json-3.11.3)


add_subdirectory(gflags)


add_subdirectory(stduuid)


add_subdirectory(uuid_v4)

add_subdirectory(Turbo-Base64-master)

add_subdirectory(cppcodec-master)

add_subdirectory(pcre2-10.45)



