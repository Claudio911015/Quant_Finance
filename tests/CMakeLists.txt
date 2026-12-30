# Help CMake find the system GTest on Debian/Ubuntu if not already set
if(NOT DEFINED GTest_DIR AND EXISTS "/usr/lib/x86_64-linux-gnu/cmake/GTest")
    set(GTest_DIR "/usr/lib/x86_64-linux-gnu/cmake/GTest")
endif()
find_package(GTest QUIET)

if(GTest_FOUND)
    add_executable(qf_tests
        test_math.cpp
        test_termstructure.cpp
        test_instruments.cpp
        test_pricingengines.cpp
        test_models.cpp
        test_risk.cpp
        test_market_environment.cpp
        test_models_interfaces.cpp
        test_pricing_engines_oop.cpp
        test_underlyings.cpp
        test_observer.cpp
        test_portfolio_var.cpp
        test_capfloor.cpp
        test_swaption.cpp
        test_daycount.cpp
        test_CVACalculator.cpp
        test_ExposureProfile.cpp
        test_PiecewiseHazardCurve.cpp
        test_ExposureEngine.cpp
        test_scenario.cpp
        test_calibration.cpp
        test_volsurface.cpp
        test_dualcurve.cpp
        test_ois_bootstrap.cpp
        test_ois_swap.cpp
        test_xccy_swap.cpp
        test_xccy_bootstrap.cpp
        test_fx_forward.cpp
        test_reproduccion_fx.cpp
        test_reproduccion_curvas.cpp
        test_reproduccion_credito.cpp
        test_reproduccion_tasas_cortas.cpp
        test_fx_option.cpp
        test_delta_normal_var.cpp
        test_bond_cashflows.cpp
        test_bond_schedule.cpp
        test_hullwhite_calibration.cpp
    )

    target_link_libraries(qf_tests PRIVATE qf GTest::gtest_main)
    target_include_directories(qf_tests PRIVATE ${CMAKE_SOURCE_DIR}/include)

    include(GoogleTest)
    gtest_discover_tests(qf_tests)
else()
    message(WARNING "GoogleTest not found — tests will not be built. Install with: sudo apt install libgtest-dev")
endif()
