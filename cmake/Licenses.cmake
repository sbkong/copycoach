# Licence texts next to the binaries: <build>/licenses/ (the CI package copies the folder as is) with
# THIRD_PARTY_NOTICES.md as the index. Every text comes from a build input (vcpkg copyright files, the Verovio
# submodule, the downloaded ORT packages, third_party/), so the folder cannot drift from what is shipped.
# Rebuilt on every configure.
set(CC_LICENSE_DIR "${CMAKE_BINARY_DIR}/licenses")
file(REMOVE_RECURSE "${CC_LICENSE_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "${CMAKE_SOURCE_DIR}/LICENSE" DESTINATION "${CC_LICENSE_DIR}")

# GPL-3.0 (the whole distribution: PortAudio with the ASIO SDK) and LGPL-3.0 (Qt, Verovio), from the Verovio tree.
configure_file("${CC_VEROVIO_SOURCE}/COPYING" "${CC_LICENSE_DIR}/GPL-3.0.txt" COPYONLY)
configure_file("${CC_VEROVIO_SOURCE}/COPYING.LESSER" "${CC_LICENSE_DIR}/LGPL-3.0.txt" COPYONLY)

# vcpkg ports that end up in the package: DLLs next to the exe, or code compiled into it.
set(_cc_license_ports
    ffmpeg fluidsynth gcem libsndfile libflac libogg libvorbis opus mpg123 mp3lame portaudio asiosdk
    libsamplerate sqlite3 nlohmann-json signalsmith-stretch signalsmith-dsp)
foreach(_port IN LISTS _cc_license_ports)
    set(_copyright "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${_port}/copyright")
    if(EXISTS "${_copyright}")
        configure_file("${_copyright}" "${CC_LICENSE_DIR}/${_port}/copyright" COPYONLY)
    else()
        message(WARNING "licence text missing for vcpkg port ${_port}: ${_copyright}")
    endif()
endforeach()

file(COPY "${CMAKE_SOURCE_DIR}/third_party/lucide/LICENSE" DESTINATION "${CC_LICENSE_DIR}/lucide")
file(COPY "${CMAKE_SOURCE_DIR}/third_party/polyhaven/README.md" DESTINATION "${CC_LICENSE_DIR}/polyhaven")
file(COPY "${CMAKE_SOURCE_DIR}/third_party/radix-colors/LICENSE" DESTINATION "${CC_LICENSE_DIR}/radix-colors")
file(COPY "${CMAKE_SOURCE_DIR}/third_party/basic_pitch/LICENSE" DESTINATION "${CC_LICENSE_DIR}/basic-pitch")
file(COPY "${CMAKE_SOURCE_DIR}/third_party/licenses/OFL-1.1.txt" DESTINATION "${CC_LICENSE_DIR}/fonts")
file(COPY
    "${CMAKE_SOURCE_DIR}/third_party/directx-shader-compiler/LICENSE-MS.txt"
    "${CMAKE_SOURCE_DIR}/third_party/directx-shader-compiler/LICENSE-LLVM.txt"
    DESTINATION "${CC_LICENSE_DIR}/directx-shader-compiler")
if(EXISTS "${CC_DOWNLOAD_DIR}/MuseScore_General_License.md")
    file(COPY "${CC_DOWNLOAD_DIR}/MuseScore_General_License.md" DESTINATION "${CC_LICENSE_DIR}/musescore-general")
endif()
if(CC_HAVE_ORT)
    file(COPY "${_ort_dir}/LICENSE" "${_ort_dir}/ThirdPartyNotices.txt" DESTINATION "${CC_LICENSE_DIR}/onnxruntime")
    file(COPY "${_webgpu_dir}/LICENSE" "${_webgpu_dir}/ThirdPartyNotices.txt"
         DESTINATION "${CC_LICENSE_DIR}/onnxruntime-webgpu")
endif()
