import os
import re

from conan import ConanFile
from conan.tools.build import can_run, check_min_cppstd
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, load


class LibstyxeConan(ConanFile):
    name = "libstyxe"
    description = "Sans-I/O 9P2000 parser and writer for C++17"
    license = "Apache-2.0"
    url = "https://github.com/abbyssoul/libstyxe"
    package_type = "library"
    settings = "os", "arch", "compiler", "build_type"
    options = {"shared": [True, False], "fPIC": [True, False]}
    default_options = {"shared": False, "fPIC": True}
    exports_sources = ("CMakeLists.txt", "cmake/*", "libstyxe.pc.in", "LICENSE",
                       "include/*", "src/*", "test/*", "examples/*")
    generators = "CMakeDeps"

    def set_version(self):
        if not self.version:
            header = load(self, os.path.join(self.recipe_folder, "include/styxe/version.hpp"))
            self.version = ".".join(re.findall(r"#define STYXE_VERSION_\w+ (\d+)", header))

    def config_options(self):
        if self.settings.os == "Windows":
            self.options.rm_safe("fPIC")

    def configure(self):
        if self.options.shared:
            self.options.rm_safe("fPIC")

    def validate(self):
        check_min_cppstd(self, "17")

    def requirements(self):
        self.requires("libsolace/0.4.1", transitive_headers=True, transitive_libs=True)

    def build_requirements(self):
        if not self.conf.get("tools.build:skip_test", default=False, check_type=bool):
            self.test_requires("gtest/1.15.0")

    def layout(self):
        cmake_layout(self)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.variables["BUILD_TESTING"] = not self.conf.get("tools.build:skip_test", default=False, check_type=bool)
        tc.variables["STYXE_VERSION"] = str(self.version)
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
        if can_run(self):
            cmake.ctest(cli_args=["--output-on-failure"])

    def package(self):
        CMake(self).install()
        copy(self, "LICENSE", src=self.source_folder, dst=os.path.join(self.package_folder, "licenses"))

    def package_info(self):
        self.cpp_info.libs = ["styxe"]
