# One HLSL source per stage. Registers follow SDL_GPU's Direct3D 12 layout
# (vertex: space0/space1, fragment: space2/space3).
#   macOS:   HLSL -> SPIR-V (glslang) -> MSL (SPIRV-Cross). Binding numbers are kept.
#   Windows: HLSL -> DXIL (dxc from the Windows SDK), because D3D12 needs DXIL.
if(WIN32)
  file(GLOB _dxc_hints "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")
  find_program(DXC_EXE dxc HINTS ${_dxc_hints} REQUIRED)
else()
  find_program(GLSLANG_EXE glslang REQUIRED)
  find_program(SPIRV_CROSS_EXE spirv-cross REQUIRED)
endif()

function(rf_add_shaders target outdir)
  set(outputs)
  file(GLOB includes CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shaders/*.hlsli ${CMAKE_SOURCE_DIR}/shaders/mesh.frag.hlsl ${CMAKE_SOURCE_DIR}/shaders/terrain.frag.hlsl ${CMAKE_SOURCE_DIR}/shaders/earth.frag.hlsl) # the last three are included by others
  file(MAKE_DIRECTORY ${outdir})
  foreach(src ${ARGN})
    get_filename_component(name ${src} NAME_WLE) # foo.vert / foo.frag
    if(name MATCHES "\\.vert$")
      set(stage vert)
      set(profile vs_6_0)
    else()
      set(stage frag)
      set(profile ps_6_0)
    endif()
    if(WIN32)
      set(out ${outdir}/${name}.dxil)
      add_custom_command(OUTPUT ${out}
        COMMAND ${DXC_EXE} -T ${profile} -E main -I ${CMAKE_SOURCE_DIR}/shaders -Fo ${out} ${src}
        DEPENDS ${src} ${includes} VERBATIM)
    else()
      set(out ${outdir}/${name}.msl)
      add_custom_command(OUTPUT ${out}
        COMMAND ${GLSLANG_EXE} -D -V -S ${stage} -e main --quiet -I${CMAKE_SOURCE_DIR}/shaders -o ${outdir}/${name}.spv ${src}
        COMMAND ${SPIRV_CROSS_EXE} ${outdir}/${name}.spv --msl --msl-version 20300 --msl-decoration-binding --output ${out}
        DEPENDS ${src} ${includes} VERBATIM)
    endif()
    list(APPEND outputs ${out})
  endforeach()
  add_custom_target(${target} DEPENDS ${outputs})
endfunction()
