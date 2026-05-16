#include <Python.h>
#include <dlfcn.h>
#include <ffi.h>
#include <string.h>
#include <assert.h>
#include <stdbool.h>

/* Macros */

#define DEBUG_MSG(...)                  \
    fprintf(stdout, __VA_ARGS__);       \
    fflush(stdout)                      \

#define NOT_IMPLEMENTED_YET(fmt, ...) \
    do { \
        fprintf(stdout, "[NOT IMPLEMENTED] " fmt "\n", ##__VA_ARGS__); \
        fflush(stdout); \
    } while (0)

#define GET_CLASS_NAME(dst, obj)                                        \
    do {                                                                \
        PyObject *class = PyObject_GetAttrString(obj, "__class__");     \
        if (class) {                                                    \
            PyObject *name = PyObject_GetAttrString(class, "__name__"); \
            if (name) {                                                 \
                dst =  PyUnicode_AsUTF8(name);                          \
                Py_DECREF(name);                                        \
            }                                                           \
            else dst = "unknown";                                       \
            Py_DECREF(class);                                           \
        }                                                               \
        else dst = "unknown";                                           \
    } while(0)                                                          \

#define GET_OBJECT_NAME(dst, obj)                               \
    do {                                                        \
    PyObject *name = PyObject_GetAttrString(obj, "__name__");   \
    if (name){                                                  \
        dst = PyUnicode_AsUTF8(name);                           \
        Py_DECREF(name);                                        \
    }                                                           \
    else dst = "unknown";                                       \
    } while (0)                                                 \

typedef enum {
    Bool = 0,
    Char ,
    Byte ,
    Ubyte,
    Int  ,
    Uint ,
    Long ,
} SIMPLE_DATA_TYPE;

enum OPTION {
    VALUE = 0,
    ARGS
};

/* Struct */

typedef struct {
    ffi_arg result;
    SIMPLE_DATA_TYPE type;
} ffi_return_struct;

typedef struct {
    void            (*func)(void);
    ffi_cif                   cif;
    ffi_type          **arg_types;
    void            **args_values;
    ffi_status             status;
    ffi_arg                result;
    size_t                   size;
} ffi_struct;

ffi_return_struct *new_ffi_return_struct() {};

size_t ffi_size(ffi_struct *f) {
    return f->size;
}

ffi_struct *new_ffi_struct(size_t size, void (*func)(void)) {
    ffi_struct *f = malloc(sizeof(ffi_struct));
    if (!f) 
        return NULL;
    memset(f, 0, sizeof(ffi_struct));
    f->size = size;
    f->func = func;
    f->arg_types   = malloc(size * sizeof(ffi_type *));
    f->args_values = malloc(size * sizeof(void *));
    return f;
}

void ffi_insert(ffi_struct *f, void *item, size_t index, enum OPTION option) {
    assert((index >= 0) && (index < f->size)); // Don 't go out of bound.

    switch (option){
        case VALUE: 
            f->args_values[index] = (void *) item; 
            break;
        case ARGS:  
            f->arg_types[index] = (ffi_type *) item;
            break;
        default:
            break;
    }
}

bool ffi_prepare(ffi_struct *f, ffi_type *rtype) {
    return ((f->status = ffi_prep_cif(&f->cif, 
                                      FFI_DEFAULT_ABI,
                                      f->size,
                                      rtype,
                                      f->arg_types)) == FFI_OK);
}

ffi_arg ffi_result(ffi_struct *f) { 
    return f->result; 
}

PyObject *ffi_return_result() {
    return Py_None;
}

void ffi_invoke_function(ffi_struct *f) {
    ffi_call(&f->cif, f->func, &f->result, f->args_values);
}

void free_ffi_struct(ffi_struct *f) {
    free(f->arg_types);
    free(f->args_values);
    free(f);
}

static PyObject *_call_function(PyObject *self, PyObject *args) {
    PyObject *args_list = NULL, *py_sym = NULL, *return_type = NULL;

    if (!PyArg_ParseTuple(args, "OOO", &py_sym, &args_list, &return_type))
        return NULL;

    if (!PyList_Check(args_list)) {
        PyErr_SetString(PyExc_TypeError, "Expected a list object");
        return NULL;
    }

    void *sym = PyLong_AsVoidPtr(py_sym);
    if (!sym && PyErr_Occurred())
        return NULL;

    Py_ssize_t length = PyList_GET_SIZE(args_list);

    ffi_struct *f = new_ffi_struct(length, FFI_FN(sym));
    if (!f)
        return PyErr_NoMemory();

    // universal storage for all arguments
    void **values = calloc(length, sizeof(void *));
    if (!values) {
        free_ffi_struct(f);
        return PyErr_NoMemory();
    }

    for (Py_ssize_t i = 0; i < length; i++) {
        PyObject *item = PyList_GetItem(args_list, i);
        const char *class_name = NULL;
        GET_CLASS_NAME(class_name, item);

        if (!PyOS_stricmp(class_name, "int")) {
            long *v = malloc(sizeof(long));
            *v = PyLong_AsLong(item);
            values[i] = v;

            ffi_insert(f, &ffi_type_slong, i, ARGS);
            ffi_insert(f, v, i, VALUE);
        } 
        else if (!PyOS_stricmp(class_name, "float")) {
            double *v = malloc(sizeof(double));
            *v = PyFloat_AsDouble(item);
            values[i] = v;

            ffi_insert(f, &ffi_type_double, i, ARGS);
            ffi_insert(f, v, i, VALUE);
        } 
        else if (!PyOS_stricmp(class_name, "bytes")) {
            char *buf = PyBytes_AsString(item);
            values[i] = buf; 
            ffi_insert(f, &ffi_type_pointer, i, ARGS);
            ffi_insert(f, &values[i], i, VALUE);
        }
        else {
            PyErr_Format(PyExc_TypeError, "Unsupported argument type: %s", class_name);
            goto fail;
        }
    }

    ffi_type *rtype = &ffi_type_void;
    const char *rtype_name;
    GET_OBJECT_NAME(rtype_name, return_type);
    if (rtype_name) {
        if (!strcmp(rtype_name, "c_int"))
            rtype = &ffi_type_slong;
         else if (!strcmp(rtype_name, "c_float")) 
            rtype = &ffi_type_double;
    }

    if (!ffi_prepare(f, rtype)) {
        PyErr_SetString(PyExc_RuntimeError, "ffi_prep_cif failed");
        goto fail;
    }

    // Call function
    ffi_invoke_function(f);
 
    //TODO: handle return function better
    PyObject *ret = Py_None;
    if (rtype == &ffi_type_slong) {
        ret = PyLong_FromLong(ffi_result(f));
    }

    // cleanup
    for (Py_ssize_t i = 0; i < length; i++)
        if (values[i] && !PyBytes_Check(PyList_GET_ITEM(args_list, i)))
            free(values[i]);

    free(values);
    free_ffi_struct(f);
    return ret;

fail:

    for (Py_ssize_t i = 0; i < length; i++)
        if (values[i] && !PyBytes_Check(PyList_GET_ITEM(args_list, i)))
            free(values[i]);
    free(values);
    free_ffi_struct(f);
    return NULL;
}

static PyObject *_dclose(PyObject *self, PyObject *args) {
    PyObject *py_handle;

    if (!PyArg_ParseTuple(args, "O", &py_handle))
        return NULL;

    void *handle = PyLong_AsVoidPtr(py_handle);
    if (dlclose(handle) != 0) {
        PyErr_SetString(PyExc_OSError, dlerror());
        return NULL;
    }

    Py_RETURN_NONE;
}

static PyObject *_dlsym(PyObject *self, PyObject *args) {
    PyObject *py_handle;
    const char *symbol;

    if (!PyArg_ParseTuple(args, "Os", &py_handle, &symbol)) 
        return NULL;
    
#ifdef DEBUG
    DEBUG_MSG("[%s DEBUG] symbol: %s \n",__func__ , symbol);
#endif

    void *handle = PyLong_AsVoidPtr(py_handle);
    void *sym    = dlsym(handle, symbol);
    if (sym == NULL) {
        PyErr_SetString(PyExc_OSError, dlerror());
        return NULL;
    }

    PyObject *result = PyLong_FromVoidPtr(sym);
    if (result == NULL)
        return NULL;

    return result;
}

static PyObject *_dlopen(PyObject *self, PyObject *args) {
    const char *file_path;
    int mode;

    // Parse args: (string, int)
    if (!PyArg_ParseTuple(args, "si", &file_path, &mode))
        return NULL;

#ifdef DEBUG
    DEBUG_MSG("[%s DEBUG] file_path: %s, mode: %s\n", __func__, file_path, Py_STRINGIFY(mode));
#endif

    void *handle = dlopen(file_path, mode);
    if (handle == NULL) {
        PyErr_SetString(PyExc_OSError, dlerror());
        return NULL;
    }

    PyObject *result = PyLong_FromVoidPtr(handle);
    if (result == NULL)
        return NULL;

    return result;
}

static PyMethodDef _minictypesmethods[] = {
    {"dlopen", _dlopen, METH_VARARGS},
    {"dlsym", _dlsym, METH_VARARGS},
    {"call_function", _call_function, METH_VARARGS},
    {"dclose", _dclose, METH_VARARGS}
};

static struct PyModuleDef _minictypesmodule = {
    PyModuleDef_HEAD_INIT,
    .m_name = "_minictypes",
    .m_doc = NULL,
    .m_methods = _minictypesmethods,
    .m_slots = NULL,
    .m_traverse = NULL,
    .m_clear = NULL,
    .m_free = NULL,
};

PyObject *PyInit__minictypes(void) {
    return PyModule_Create(&_minictypesmodule);
}