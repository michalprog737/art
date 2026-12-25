# Zbiera program z wtyczkami Qt, modułami QML i wszystkimi bibliotekami DLL.
# cmake -DEXE=... -DLIB=<env>/Library -DOUT=... -P deploy.cmake
file(REAL_PATH "${OUT}" OUT)
set(Q "${LIB}/lib/qt6")
foreach(d platforms imageformats styles tls)
  if(EXISTS "${Q}/plugins/${d}")
    file(COPY "${Q}/plugins/${d}" DESTINATION "${OUT}/plugins")
  endif()
endforeach()
file(COPY "${Q}/qml/QtQuick" "${Q}/qml/QtQml" "${Q}/qml/QtCore" DESTINATION "${OUT}/qml" PATTERN "*.pdb" EXCLUDE PATTERN "designer" EXCLUDE PATTERN "Studio" EXCLUDE PATTERN "VirtualKeyboard" EXCLUDE)
file(GLOB_RECURSE mods "${OUT}/plugins/*.dll" "${OUT}/qml/*.dll")
file(GET_RUNTIME_DEPENDENCIES EXECUTABLES "${EXE}" MODULES ${mods} DIRECTORIES "${LIB}/bin" "${LIB}/../"
  RESOLVED_DEPENDENCIES_VAR deps UNRESOLVED_DEPENDENCIES_VAR miss
  PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-" POST_EXCLUDE_REGEXES "[Ss]ystem32")
file(COPY ${deps} DESTINATION "${OUT}")
# biblioteki uruchomieniowe Visual C++, których może brakować na komputerze użytkownika
file(GLOB vc "${LIB}/../vcruntime140*.dll" "${LIB}/../msvcp140*.dll" "${LIB}/../concrt140.dll" "${LIB}/../vcomp140.dll")
file(COPY ${vc} DESTINATION "${OUT}")
file(WRITE "${OUT}/qt.conf" "[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\n")
list(LENGTH deps n)
message(STATUS "Biblioteki: ${n}; brakujące: ${miss}")
