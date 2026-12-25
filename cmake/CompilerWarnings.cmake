function(koyu_apply_compiler_options target_name)
    target_compile_features(${target_name} PUBLIC cxx_std_23)

    target_compile_definitions(${target_name}
        PUBLIC
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            UNICODE
            _UNICODE
            _WIN32_WINNT=0x0A00
            NTDDI_VERSION=0x0A000008
    )

    if(MSVC)
        target_compile_options(${target_name}
            PUBLIC
                /utf-8
                /Zc:__cplusplus
                /permissive-
            PRIVATE
                /W4
                /EHsc
                /bigobj
                /Zc:preprocessor
                /wd4100
        )
    endif()
endfunction()
