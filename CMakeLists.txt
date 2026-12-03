cmake_minimum_required(VERSION 3.15)

project(NonDominatedPoints
    VERSION 0.1.0
    DESCRIPTION "Maxima (non-dominated points) of a d-dimensional point set"
    LANGUAGES CXX
)

# ----------------------------------------------------------------------------
# Options
# ----------------------------------------------------------------------------
option(NDP_ENABLE_MPI   "Build the MPI programs (requires an MPI installation)" ON)
option(NDP_BUILD_TESTS  "Build the validator and register it with CTest"        ON)
option(NDP_SANITIZE     "Enable AddressSanitizer + UndefinedBehaviorSanitizer"  OFF)
option(NDP_WARNINGS_AS_ERRORS "Treat compiler warnings as errors"               OFF)

# ----------------------------------------------------------------------------
# Language standard and default build type
# ----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _is_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)
endif()

# ----------------------------------------------------------------------------
# Shared compile options (warnings / sanitizers) as an interface target.
# Optimisation level comes from CMAKE_BUILD_TYPE (Release => -O3 -DNDEBUG).
# ----------------------------------------------------------------------------
add_library(ndp_options INTERFACE)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    target_compile_options(ndp_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    )
    if(NDP_WARNINGS_AS_ERRORS)
        target_compile_options(ndp_options INTERFACE -Werror)
    endif()
    if(NDP_SANITIZE)
        target_compile_options(ndp_options INTERFACE
            -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(ndp_options INTERFACE
            -fsanitize=address,undefined)
    endif()
elseif(MSVC)
    target_compile_options(ndp_options INTERFACE /W4)
    if(NDP_WARNINGS_AS_ERRORS)
        target_compile_options(ndp_options INTERFACE /WX)
    endif()
endif()

# GCC 8 keeps std::filesystem in a separate library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    target_link_libraries(ndp_options INTERFACE stdc++fs)
endif()

# ----------------------------------------------------------------------------
# Core library
# ----------------------------------------------------------------------------
set(NDP_LIBRARY_SOURCES
    src/antichain.cpp
    src/benchmark.cpp
    src/benchmark_runner.cpp
    src/brute_force_maxima.cpp
    src/dataset.cpp
    src/filter.cpp
    src/maxima2.cpp
    src/partition.cpp
    src/point_set.cpp
    src/print.cpp
    src/sorting.cpp
    src/split_u.cpp
    src/threshold.cpp
    src/tie_inputs.cpp
)

add_library(nondom STATIC ${NDP_LIBRARY_SOURCES})
target_include_directories(nondom PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(nondom PUBLIC ndp_options)

# ----------------------------------------------------------------------------
# Serial executables
# ----------------------------------------------------------------------------
add_executable(Maxima_method src/main.cpp)
target_link_libraries(Maxima_method PRIVATE nondom)

add_executable(brute_force src/main_bruteforce.cpp)
target_link_libraries(brute_force PRIVATE nondom)

# Peak-memory and million-point measurements; the quadratic baseline cannot run
# these datasets, so they are measured on their own.
add_executable(large_benchmark tools/large_benchmark.cpp)
target_link_libraries(large_benchmark PRIVATE nondom)

# Either sequential algorithm on one dataset file, for the comparison of all
# methods on identical inputs.
add_executable(sequential_benchmark tools/sequential_benchmark.cpp)
target_link_libraries(sequential_benchmark PRIVATE nondom)

# Worst case for both algorithms: an antichain, where every point is maximal
# and nothing can be pruned early.
add_executable(worst_case_benchmark tools/worst_case_benchmark.cpp)
target_link_libraries(worst_case_benchmark PRIVATE nondom)

# The same antichain written out as a dataset file, so the MPI programs can be
# measured on the identical input.
add_executable(antichain_dataset tools/antichain_dataset.cpp)
target_link_libraries(antichain_dataset PRIVATE nondom)

# Inputs with many equal coordinate values, where a careless tie rule turns the
# divide-and-conquer recursion quadratic.
add_executable(tie_benchmark tools/tie_benchmark.cpp)
target_link_libraries(tie_benchmark PRIVATE nondom)

# The same tie-heavy inputs written out as dataset files, for the MPI programs.
add_executable(tie_dataset tools/tie_dataset.cpp)
target_link_libraries(tie_dataset PRIVATE nondom)

# ----------------------------------------------------------------------------
# Validation / tests
# ----------------------------------------------------------------------------
if(NDP_BUILD_TESTS)
    enable_testing()

    # Every test gets a time bound. A hung MPI runtime (or a deadlocked
    # algorithm) must show up as one failed test within seconds, not as a suite
    # that never returns.
    function(ndp_add_test name timeout_seconds)
        add_test(NAME ${name} COMMAND ${ARGN})
        set_tests_properties(${name} PROPERTIES TIMEOUT ${timeout_seconds})
    endfunction()

    add_executable(validator
        validation/validation_main.cpp
        validation/validator.cpp
    )
    target_link_libraries(validator PRIVATE nondom)

    # The validator loads "../validation/test_datasets/TestN.txt", so run it
    # from <source>/validation. This works for any build directory location.
    ndp_add_test(validator 120 validator)
    set_tests_properties(validator PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/validation
    )
    # validator exits non-zero on failure; also check its case count so that a
    # dataset that silently fails to load cannot reduce the coverage unnoticed.
    set_tests_properties(validator PROPERTIES
        PASS_REGULAR_EXPRESSION "Passed : 16 / 16"
    )

    # Randomized differential test against the brute-force reference. Runs in
    # memory, so it needs no data files and no particular working directory.
    add_executable(differential_test validation/differential_test.cpp)
    target_link_libraries(differential_test PRIVATE nondom)

    ndp_add_test(differential_test 60 differential_test)

    # The dominance predicate, on its own. Both algorithms share it, so a
    # difference between them cannot expose a mistake in it.
    add_executable(dominance_test validation/dominance_test.cpp)
    target_link_libraries(dominance_test PRIVATE nondom)
    ndp_add_test(dominance_relation 60 dominance_test)

    # Inputs the random test never generates: empty, single point, duplicates,
    # one dimension, everything in one tie group.
    add_executable(edge_case_test validation/edge_case_test.cpp)
    target_link_libraries(edge_case_test PRIVATE nondom)
    ndp_add_test(edge_cases 60 edge_case_test)

    # The merge helpers (PartitionV / SplitU / FILTER) with their contracts
    # spelled out, including the weak-dominance tie rule FILTER depends on.
    add_executable(partition_filter_test validation/partition_filter_test.cpp)
    target_link_libraries(partition_filter_test PRIVATE nondom)
    ndp_add_test(partition_filter 60 partition_filter_test)

    # Large tie groups on the split coordinate: compared with the reference,
    # and one 200 000-point case whose time bound catches a quadratic fallback.
    add_executable(tie_test validation/tie_test.cpp)
    target_link_libraries(tie_test PRIVATE nondom)
    ndp_add_test(tie_groups 30 tie_test)

    # MAXIMA2 and FILTER solve small subproblems directly, so on the small
    # inputs most tests use, the recursion would hardly run. The same tests are
    # therefore also built against a copy of the library with both cut-offs
    # disabled, which sends every input through the full recursion.
    add_library(nondom_full_recursion STATIC ${NDP_LIBRARY_SOURCES})
    target_include_directories(nondom_full_recursion PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    )
    target_link_libraries(nondom_full_recursion PUBLIC ndp_options)
    target_compile_definitions(nondom_full_recursion PRIVATE
        NDP_MAXIMA_SMALL_RANGE=1
        NDP_FILTER_PAIRWISE_LIMIT=0
    )

    foreach(name differential_test edge_case_test partition_filter_test tie_test)
        add_executable(${name}_full_recursion validation/${name}.cpp)
        target_link_libraries(${name}_full_recursion PRIVATE nondom_full_recursion)
        ndp_add_test(${name}_full_recursion 60 ${name}_full_recursion)
    endforeach()

    # Pipeline tests: the loader's refusal paths, the CSV upsert behaviour the
    # plots depend on, the suite's handling of missing datasets, and the
    # antichain generator behind the worst-case measurements. All of them write
    # to a temporary directory only.
    add_executable(dataset_test validation/dataset_test.cpp)
    target_link_libraries(dataset_test PRIVATE nondom)
    ndp_add_test(dataset_loader 60 dataset_test)

    add_executable(benchmark_csv_test validation/benchmark_csv_test.cpp)
    target_link_libraries(benchmark_csv_test PRIVATE nondom)
    ndp_add_test(benchmark_pipeline 60 benchmark_csv_test)

    add_executable(antichain_test validation/antichain_test.cpp)
    target_link_libraries(antichain_test PRIVATE nondom)
    ndp_add_test(antichain_generator 60 antichain_test)
endif()

# ----------------------------------------------------------------------------
# MPI executables (optional)
# ----------------------------------------------------------------------------
if(NDP_ENABLE_MPI)
    find_package(MPI COMPONENTS CXX)

    if(MPI_CXX_FOUND)
        # Flat-array implementation of the algorithm; takes only the dataset
        # loader from the core library.
        add_executable(MPI_Marrygomethod mpi_src/mpi_marry_go_round_method.cpp)
        target_link_libraries(MPI_Marrygomethod PRIVATE MPI::MPI_CXX nondom)

        # These use Item / Dominates / BruteForceMaxima from the core library.
        add_executable(MPI_Ringmethod mpi_src/mpi_ring_method.cpp)
        target_link_libraries(MPI_Ringmethod PRIVATE MPI::MPI_CXX nondom)

        add_executable(MPI_FanInOut mpi_src/mpi_fan_in_out.cpp)
        target_link_libraries(MPI_FanInOut PRIVATE MPI::MPI_CXX nondom)

        # Distributed MAXIMA2: slabs of the sorted input, combined by a
        # pairwise merge tree, by one all-gather and a filter on every rank,
        # or by rotating the slabs between ranks until every pair has met.
        add_executable(MPI_DnC_Tree mpi_src/MPI_DnC_Tree.cpp)
        target_link_libraries(MPI_DnC_Tree PRIVATE MPI::MPI_CXX nondom)

        add_executable(MPI_DnC_AllGather mpi_src/MPI_DnC_AllGather.cpp)
        target_link_libraries(MPI_DnC_AllGather PRIVATE MPI::MPI_CXX nondom)

        add_executable(MPI_DnC_Rotation mpi_src/MPI_DnC_Rotation.cpp)
        target_link_libraries(MPI_DnC_Rotation PRIVATE MPI::MPI_CXX nondom)

        # Correctness of the distributed programs. They only ever printed their
        # result, so nothing checked them automatically; each is now run on an
        # 8-point fixture whose answer is 4 maxima, at the process counts where
        # the token passing wraps around. The marry-go-round program has a
        # separate code path at one process, which is covered as well.
        if(NDP_BUILD_TESTS AND MPIEXEC_EXECUTABLE)
            set(MPI_TEST_DATASET
                ${CMAKE_CURRENT_SOURCE_DIR}/validation/test_datasets/MPI_Test.txt)

            # The marry-go-round program writes its CSV relative to the parent
            # of the working directory.
            file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mpi_work)
            file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/results)

            # On macOS, MPICH's default libfabric provider can hang in
            # MPI_Finalize after the program has finished and printed its
            # result. Whether it does depends only on how the binary is laid
            # out (the same object file hangs or not depending on linker
            # flags), so it is a runtime problem, not one in these programs.
            # The tcp provider finalizes reliably. Open MPI ignores the
            # variable.
            set(MPI_TEST_ENVIRONMENT "")
            if(APPLE)
                set(MPI_TEST_ENVIRONMENT "FI_PROVIDER=tcp")
            endif()

            # The bound is generous for eight points, but it is what turns a
            # deadlock (or an MPI runtime that hangs in MPI_Finalize) into a
            # failed test instead of a suite that has to be interrupted.
            foreach(count 1 2 3)
                ndp_add_test(mpi_marry_go_round_p${count} 20
                    ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG}
                    ${count} ${MPIEXEC_PREFLAGS}
                    $<TARGET_FILE:MPI_Marrygomethod>
                    ${MPI_TEST_DATASET})
                set_tests_properties(mpi_marry_go_round_p${count} PROPERTIES
                    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mpi_work
                    ENVIRONMENT "${MPI_TEST_ENVIRONMENT}"
                    PASS_REGULAR_EXPRESSION "maxima=4")
            endforeach()

            foreach(program MPI_Ringmethod MPI_FanInOut)
                foreach(count 2 3)
                    ndp_add_test(${program}_p${count} 20
                        ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG}
                        ${count} ${MPIEXEC_PREFLAGS}
                        $<TARGET_FILE:${program}>
                        ${MPI_TEST_DATASET})
                    set_tests_properties(${program}_p${count} PROPERTIES
                        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mpi_work
                        ENVIRONMENT "${MPI_TEST_ENVIRONMENT}"
                        PASS_REGULAR_EXPRESSION "Final maxima: 4")
                endforeach()
            endforeach()

            # The distributed MAXIMA2 programs check their full result, not only
            # its size, with --verify. Besides the fixture they run on two
            # tie-heavy inputs: one tie group on the split coordinate, which
            # forces slab boundaries to move and leaves slabs empty, and three
            # values per coordinate, which adds ties and duplicates everywhere.
            set(MPI_TIE_DIR ${CMAKE_CURRENT_BINARY_DIR}/mpi_work/tie_inputs)
            file(MAKE_DIRECTORY ${MPI_TIE_DIR})

            ndp_add_test(mpi_tie_inputs 30
                ${CMAKE_COMMAND} -E chdir ${MPI_TIE_DIR}
                sh -c "$<TARGET_FILE:tie_dataset> block.txt block 60 4 3000 && $<TARGET_FILE:tie_dataset> grid.txt grid 3 5 3000")
            set_tests_properties(mpi_tie_inputs PROPERTIES
                FIXTURES_SETUP mpi_tie_inputs)

            foreach(program MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation)
                foreach(count 1 2 3 5)
                    ndp_add_test(${program}_p${count} 20
                        ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG}
                        ${count} ${MPIEXEC_PREFLAGS}
                        $<TARGET_FILE:${program}>
                        ${MPI_TEST_DATASET} --verify)
                    set_tests_properties(${program}_p${count} PROPERTIES
                        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mpi_work
                        ENVIRONMENT "${MPI_TEST_ENVIRONMENT}"
                        PASS_REGULAR_EXPRESSION "maxima=4.*verified=yes")
                endforeach()

                foreach(input block grid)
                    foreach(count 3 8)
                        ndp_add_test(${program}_${input}_p${count} 30
                            ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG}
                            ${count} ${MPIEXEC_PREFLAGS}
                            $<TARGET_FILE:${program}>
                            ${MPI_TIE_DIR}/${input}.txt --verify)
                        set_tests_properties(${program}_${input}_p${count}
                            PROPERTIES
                            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mpi_work
                            ENVIRONMENT "${MPI_TEST_ENVIRONMENT}"
                            FIXTURES_REQUIRED mpi_tie_inputs
                            PASS_REGULAR_EXPRESSION "verified=yes")
                    endforeach()
                endforeach()
            endforeach()
        elseif(NDP_BUILD_TESTS)
            message(WARNING
                "mpiexec not found: the MPI correctness tests are not registered.")
        endif()
    else()
        message(WARNING
            "MPI not found: skipping MPI programs. "
            "Install MPI or configure with -DNDP_ENABLE_MPI=OFF.")
    endif()
endif()