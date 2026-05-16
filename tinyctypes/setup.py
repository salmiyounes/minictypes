import subprocess
from setuptools import setup, Extension

def pkg_config(pkg, flag):
    try:
        return subprocess.check_output(["pkg-config", flag, pkg]).decode().strip().split()
    except subprocess.CalledProcessError:
        return []

include_dirs = pkg_config("libffi", "--cflags-only-I")
include_dirs = [d[2:] for d in include_dirs]  # strip '-I'

library_dirs = pkg_config("libffi", "--libs-only-L")
library_dirs = [d[2:] for d in library_dirs]  # strip '-L'

libraries = pkg_config("libffi", "--libs-only-l")
libraries = [d[2:] for d in libraries]  # strip '-l'

setup(
    name="_minictypes",
    ext_modules=[
        Extension(
            "_minictypes",
            sources=["minictypes.c"],
            include_dirs=["."] + include_dirs,
            library_dirs=library_dirs,
            libraries=libraries,
        ),
    ],
)
