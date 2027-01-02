# Unit tests for range-model-lib (QTest based).
#
# Enabled by configuring the project with -DRANGE_BUILD_TESTS=ON.
# Run with `ctest` from the build directory.

find_package(Qt6 REQUIRED COMPONENTS Test)

set(CMAKE_AUTOMOC ON)

set(range_model_lib_tests
    tst_node
    tst_element
    tst_element_neighbors
    tst_segment
    tst_intersection_search
    tst_triangle
    tst_polygon
    tst_tetrahedron
    tst_sparse_vector
    tst_sparse_matrix
    tst_material
    tst_time_solver
    tst_step
    tst_surface_normals
    tst_surface_reconstruction
    tst_surface_remeshing
    tst_entity_group_data
    tst_file_utils
    tst_model_file_version
    tst_boundary_condition
    tst_model_ascii
    tst_model_json
    tst_smoothed_variable
    tst_stream_line
    tst_mesh_size_function
    tst_mesh_keep_results
    tst_mesh_points_lines
    tst_mesh_range_generator
    tst_mesh_second_order
    tst_problem_task_item
    tst_file_io_bool
)

foreach(test_name IN LISTS range_model_lib_tests)
    qt_add_executable(${test_name} ${test_name}.cpp)
    target_link_libraries(${test_name}
        PRIVATE
            range-model-lib
            Qt6::Test
    )
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
