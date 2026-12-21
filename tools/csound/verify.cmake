# Bind the source delivery to both libraries. Never execute files from the archive.
file(READ "${ROOT}/delivery.json" manifest)
foreach(path IN ITEMS bin/csound7_64.dll plugins64/deprecated.dll CSOUND-NOTICES.txt Csound-source.zip)
  string(JSON expected GET "${manifest}" "${path}")
  file(SHA256 "${ROOT}/${path}" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Csound delivery mismatch: ${path}")
  endif()
endforeach()
