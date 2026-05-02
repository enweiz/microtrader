add_executable(Manager
    main.cpp
    manager.cpp
)
target_link_libraries(Manager PRIVATE common ddb ctp_wrapper)

# Deploy TTS (openctp 7x24) DLLs alongside executables for runtime loading
set(TTS_WIN64_DIR "${CMAKE_SOURCE_DIR}/tts/win64")
if(EXISTS "${TTS_WIN64_DIR}")
    file(GLOB TTS_DLLS "${TTS_WIN64_DIR}/*.dll")
    foreach(TTS_DLL ${TTS_DLLS})
        get_filename_component(DLL_NAME ${TTS_DLL} NAME)
        add_custom_command(TARGET Manager POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${TTS_DLL}"
                "${CMAKE_BINARY_DIR}/bin/"
            COMMENT "Deploying TTS DLL: ${DLL_NAME}"
        )
    endforeach()
else()
    message(WARNING "TTS win64 directory not found: ${TTS_WIN64_DIR}")
endif()
