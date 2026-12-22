# Qt Test is not in the top-level find_package because the application itself
# does not link it; pulling it in here keeps a Qt install without the Test
# module able to build the app.
find_package(Qt6 6.5 REQUIRED COMPONENTS Test)

qt_add_executable(test_slic
    test_slic.cpp
)

target_link_libraries(test_slic
    PRIVATE
        slic
        Qt::Test
)

add_test(NAME slic COMMAND test_slic)
