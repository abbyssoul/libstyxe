import os

from conan import ConanFile
from conan.errors import ConanInvalidConfiguration
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get

required_conan_version = ">=2.0"


class LibstyxeConan(ConanFile):
    name = "libstyxe"
    package_type = "library"
    description = "Sans-I/O implementation of the 9P2000 protocol and its Unix, Linux and Erlang extensions"
    license = "Apache-2.0"
    url = "https://github.com/conan-io/conan-center-index"
    homepage = "https://github.com/abbyssoul/libstyxe"
    topics = ("9p", "plan9", "sans-io", "protocol")
    settings = "os", "arch", "compiler", "build_type"
    options = {"shared": [True, False], "fPIC": [True, False]}
    default_options = {"shared": False, "fPIC": True}

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC

    def configure(self):
        if self.options.shared:
            self.options.rm_safe("fPIC")

    def layout(self):
        cmake_layout(self, src_folder="src")

    def requirements(self):
        self.requires("libsolace/0.5.1", transitive_headers=True, transitive_libs=True)

    def validate(self):
        if self.settings.os == "Windows":
            raise ConanInvalidConfiguration("libsolace does not support Windows")
        if self.settings.compiler.cppstd:
            check_min_cppstd(self, "17")

    def source(self):
        get(self, **self.conan_data["sources"][self.version], strip_root=True)

    def generate(self):
        CMakeDeps(self).generate()
        tc = CMakeToolchain(self)
        tc.cache_variables["STYXE_BUILD_TESTS"] = False
        tc.cache_variables["STYXE_BUILD_EXAMPLES"] = False
        tc.cache_variables["PKG_CONFIG"] = False
        tc.cache_variables["STYXE_VERSION"] = str(self.version)
        tc.variables["STYXE_VERSION"] = str(self.version)
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        CMake(self).install()
        copy(self, "LICENSE", self.source_folder, os.path.join(self.package_folder, "licenses"))

    def package_info(self):
        self.cpp_info.libs = ["styxe"]
