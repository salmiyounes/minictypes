#ifndef MINICTYPES_H
#define MINICTYPES_H

#include <Python.h>

static PyObject *_call_function(PyObject *self, PyObject *args);

static PyObject *_dclose(PyObject *self, PyObject *args);

static PyObject *_dlsym(PyObject *self, PyObject *args);

static PyObject *_dlopen(PyObject *self, PyObject *args);

#endif // MINICTYPES_H