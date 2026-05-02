add_executable(DualMA
    main.cpp
    dual_ma_strategy.cpp
)
target_link_libraries(DualMA PRIVATE strategy common)
