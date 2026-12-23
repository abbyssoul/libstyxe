"""Conan 2 recipe for libstyxe.

This recipe builds the package from the sources in this repository. It is used for local development
(`conan install .`), for CI (`conan create .`) and as the base of the ConanCenter recipe in ci/conancenter/.
"""
import os
import re

from conan import ConanFile
from conan.errors import ConanInvalidConfiguration
from conan.tools.build import can_run, check_min_cppstd
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout
from conan.tools.files import copy, load
from conan.tools.scm import Git, Version

required_conan_version = ">=2.0"


class LibstyxeConan(ConanFile):
    name = "libstyxe"
    description = "Sans-I/O 9P2000 parser and writer for C++17"
    license = "Apache-2.0"
    url = "https://github.com/abbyssoul/libstyxe"
    homepage = "https://github.com/abbyssoul/libstyxe"
    topics = ("9p", "9P2000", "styx", "protocol", "parser", "c++")

    package_type = "library"
    settings = "os", "arch", "compiler", "build_type"
    options = {
        "shared": [True, False],
        "fPIC": [True, False],
    }
    default_options = {
        "shared": False,
        "fPIC": True,
    }

    exports_sources = (
        "CMakeLists.txt", "LICENSE", "libstyxe.pc.in",
        "cmake/*", "include/*", "src/*", "test/*", "examples/*",
    )

    @property
    def _min_cppstd(self):
        return 17

    @property
    def _compilers_minimum_version(self):
        return {
            "gcc": "8",
            "clang": "7",
            "apple-clang": "12",
            "msvc": "192",
        }

    @property
    def _with_tests(self):
        return not self.conf.get("tools.build:skip_test", default=False, check_type=bool)

    def set_version(self):
        if self.version:
            return
        if os.path.exists(os.path.join(self.recipe_folder, ".git")):
            describe = Git(self, self.recipe_folder).run("describe --tags --always").lstrip("v")
            if re.match(r"\d+\.\d+\.\d+", describe):
                self.version = re.sub(r"-(\d+)-g([0-9a-f]+)$", r"-\1.g\2", describe)
                return
        header = load(self, os.path.join(self.recipe_folder, "include", "styxe", "version.hpp"))
        self.version = re.search(r'#define STYXE_VERSION_STRING "([^"]+)"', header).group(1)

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC

    def configure(self):
        if self.options.shared:
            self.options.rm_safe("fPIC")
            if self.settings.os == "Windows":
                # A DLL with its own copy of libsolace would register its error messages where no one else finds them
                self.options["libsolace"].shared = True

    def layout(self):
        cmake_layout(self)

    def requirements(self):
        # Public headers include libsolace headers and expose its types.
        self.requires("libsolace/[>=0.5.1 <1, include_prerelease]", transitive_headers=True, transitive_libs=True)

    def validate(self):
        check_min_cppstd(self, self._min_cppstd)

        minimum_version = self._compilers_minimum_version.get(str(self.settings.compiler), False)
        if minimum_version and Version(self.settings.compiler.version) < minimum_version:
            raise ConanInvalidConfiguration(
                f"{self.ref} requires C++{self._min_cppstd}, which your compiler does not support."
            )

    def build_requirements(self):
        if self._with_tests:
            self.test_requires("gtest/1.18.0")

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["STYXE_BUILD_TESTS"] = self._with_tests
        tc.variables["STYXE_BUILD_TESTS"] = self._with_tests
        tc.cache_variables["STYXE_BUILD_EXAMPLES"] = False
        tc.cache_variables["STYXE_VERSION"] = str(self.version)
        tc.variables["STYXE_VERSION"] = str(self.version)
        tc.generate()

        CMakeDeps(self).generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

        if self._with_tests and can_run(self):
            cmake.build(target="test_styxe")
            # Run ctest directly so a failing run prints the test output, not just an exit code.
            # The timeout turns a hung test into a failure that shows its output.
            cmake.ctest(cli_args=["--output-on-failure", "--timeout", "300"])

    def package(self):
        cmake = CMake(self)
        cmake.install()
        copy(self, "LICENSE", dst=os.path.join(self.package_folder, "licenses"), src=self.source_folder)

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "libstyxe")
        self.cpp_info.set_property("cmake_target_name", "libstyxe::libstyxe")
        self.cpp_info.set_property("pkg_config_name", "libstyxe")
        self.cpp_info.libs = ["styxe"]
