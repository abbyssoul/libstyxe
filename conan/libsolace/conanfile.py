"""Build the pinned libsolace 0.4.1 sources without their Conan 1 integration."""
import os

from conan import ConanFile
from conan.tools.cmake import CMake, cmake_layout
from conan.tools.files import copy, replace_in_file
from conan.tools.scm import Git


class LibsolaceConan(ConanFile):
    name = "libsolace"
    version = "0.4.1"
    license = "Apache-2.0"
    package_type = "static-library"
    settings = "os", "arch", "compiler", "build_type"
    exports_sources = "CMakeLists.txt"
    generators = "CMakeToolchain"

    def layout(self):
        cmake_layout(self)

    def source(self):
        repo = os.getenv("LIBSOLACE_REPOSITORY", "https://github.com/abbyssoul/libsolace.git")
        Git(self).clone(url=repo, target="upstream")
        Git(self, folder="upstream").checkout("390c3094af1837715787c33297720bf514f04710")
        # GCC 15 no longer supplies these declarations through transitive includes.
        for header in ("array.hpp", "vector.hpp", "hashing/messageDigest.hpp"):
            replace_in_file(self, "upstream/include/solace/" + header,
                            "#pragma once", "#pragma once\n#include <initializer_list>")

        # The public Result templates use std::result_of, removed in C++20.
        result = "upstream/include/solace/result.hpp"
        replace_in_file(self, result, "#pragma once", "#pragma once\n#include <type_traits>")
        for args, types in (("void", "F"), ("V", "F, V"), ("E", "F, E")):
            replace_in_file(self, result, f"std::result_of<F({args})>", f"std::invoke_result<{types}>")

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        CMake(self).install()
        copy(self, "LICENSE", src=os.path.join(self.source_folder, "upstream"),
             dst=os.path.join(self.package_folder, "licenses"))

    def package_info(self):
        self.cpp_info.libs = ["solace"]
        if self.settings.os == "Linux":
            self.cpp_info.system_libs = ["m"]
