# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-src")
  file(MAKE_DIRECTORY "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-src")
endif()
file(MAKE_DIRECTORY
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-build"
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix"
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/tmp"
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/src/raylib-populate-stamp"
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/src"
  "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/src/raylib-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/src/raylib-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "D:/_SEM_3/Database/maze-solver/build2/_deps/raylib-subbuild/raylib-populate-prefix/src/raylib-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
