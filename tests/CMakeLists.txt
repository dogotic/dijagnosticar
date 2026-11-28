function(dijagnosticar_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE dijagnosticar_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # The emulator-based tests need no display or Bluetooth hardware.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

dijagnosticar_add_test(tst_obdmessages)
dijagnosticar_add_test(tst_ecuscanner)
dijagnosticar_add_test(tst_dtc)
dijagnosticar_add_test(tst_live)
