include("${CMAKE_CURRENT_SOURCE_DIR}/FetchDependencies.cmake")

# FAST_FLOAT
add_library(fast_float INTERFACE)
target_include_directories(fast_float INTERFACE "${fastfloat_SOURCE_DIR}/include")

# FOLLY
set(folly_include_dir "${folly_SOURCE_DIR}")
set(folly_src_dir "${folly_SOURCE_DIR}/folly")
add_library(folly)
target_include_directories(folly PUBLIC "${folly_include_dir}")
set(folly_FLAGS
    -DFOLLY_NO_CONFIG=1
    -DFOLLY_MOBILE=1
    -DFOLLY_USE_LIBCPP=1
    -DFOLLY_HAVE_RECVMMSG=1
    -DFOLLY_HAVE_PTHREAD=1
    -std=c++20
    -Wno-comma
    -Wno-shorten-64-to-32
    -Wno-documentation
    -faligned-new)
target_compile_options(folly PUBLIC ${folly_FLAGS})
target_sources(
  folly
  PRIVATE "${folly_src_dir}/SharedMutex.cpp"
          "${folly_src_dir}/concurrency/CacheLocality.cpp"
          "${folly_src_dir}/detail/Futex.cpp"
          "${folly_src_dir}/portability/Malloc.cpp"
          "${folly_src_dir}/synchronization/ParkingLot.cpp"
          "${folly_src_dir}/system/ThreadId.cpp"
          "${folly_src_dir}/lang/SafeAssert.cpp"
          "${folly_src_dir}/lang/ToAscii.cpp"
          "${folly_src_dir}/json/dynamic.cpp"
          "${folly_src_dir}/json/json_pointer.cpp"
          "${folly_src_dir}/json/json.cpp"
          "${folly_src_dir}/hash/SpookyHashV2.cpp"
          "${folly_src_dir}/Conv.cpp"
          "${folly_src_dir}/Format.cpp"
          "${folly_src_dir}/memory/detail/MallocImpl.cpp"
          "${folly_src_dir}/Unicode.cpp"
          "${folly_src_dir}/ScopeGuard.cpp")
target_link_libraries(folly PUBLIC Boost::context Boost::algorithm
                                   Boost::intrusive fmt glog double-conversion fast_float)

# LIBEVENT
add_library(libevent)
set(libevent_include_dirs
    "${patches_dir}/libevent"
    "${libevent_SOURCE_DIR}/include"
    "${libevent_SOURCE_DIR}/compat"
)
target_include_directories(libevent PUBLIC
    ${libevent_include_dirs}
)
target_sources(libevent PRIVATE
    "${libevent_SOURCE_DIR}/event.c"
    "${libevent_SOURCE_DIR}/buffer.c"
    "${libevent_SOURCE_DIR}/bufferevent.c"
    "${libevent_SOURCE_DIR}/bufferevent_filter.c"
    "${libevent_SOURCE_DIR}/bufferevent_pair.c"
    "${libevent_SOURCE_DIR}/bufferevent_ratelim.c"
    "${libevent_SOURCE_DIR}/bufferevent_sock.c"
    "${libevent_SOURCE_DIR}/epoll.c"
    "${libevent_SOURCE_DIR}/evmap.c"
    "${libevent_SOURCE_DIR}/evthread.c"
    "${libevent_SOURCE_DIR}/evthread_pthread.c"
    "${libevent_SOURCE_DIR}/evutil.c"
    "${libevent_SOURCE_DIR}/evutil_rand.c"
    "${libevent_SOURCE_DIR}/evutil_time.c"
    "${libevent_SOURCE_DIR}/listener.c"
    "${libevent_SOURCE_DIR}/log.c"
    "${libevent_SOURCE_DIR}/poll.c"
    "${libevent_SOURCE_DIR}/signal.c"
    "${libevent_SOURCE_DIR}/strlcpy.c"
    "${libevent_SOURCE_DIR}/select.c"
)

include("${patches_dir}/libevent/${OHOS_ARCH}/LibEventCompileDefinitions.cmake")

# HERMES
add_library(hermes-engine::libhermes SHARED IMPORTED)
target_compile_definitions(hermes-engine::libhermes INTERFACE
 # TODO: check if building in debug mode
                    HERMES_ENABLE_DEBUGGER)
set_property(
  TARGET hermes-engine::libhermes
  PROPERTY IMPORTED_LOCATION
           "${third_party_dir}/prebuilt/${OHOS_ARCH}/libhermes.so")
set(hermes_include_dirs "${hermes_SOURCE_DIR}/API"
                        "${hermes_SOURCE_DIR}/public")

add_subdirectory("rn")
add_subdirectory("jsvm")
