from typing import (
    TypeAlias,
    List,
    Tuple,
    Any
)
from ._minictypes import dlopen, dlsym, call_function, dclose

MODES: TypeAlias = int
RTLD_LAZY: MODES = 1
RTLD_NOW: MODES = 2

def _convert_args(argtypes: List[Any], args: Tuple[Any]) -> List[Any]:
    converted: List[Any] = []
    for atype, arg in zip(argtypes, args):
        if hasattr(atype, 'to_c'):
            converted.append(arg.to_c())
        elif isinstance(arg, str):
            converted.append(arg.encode('utf-8'))
        else:
            converted.append(arg)
    return converted

def _convert_result(restype: Any, raw_result: Any) -> Any:
    if hasattr(restype, 'from_c'):
        return restype.from_c(raw_result)
    return raw_result

class SimpleCdata(object):
    pass

class c_int(SimpleCdata):
    def __init__(self, value: int | None) -> None:
        super().__init__()
        self.value = value
        self.__type__ = 'i'
    
    def __repr__(self) -> str:
        return ""
    
    def to_c(self) -> int | None:
        return self.value

    @classmethod
    def from_c(cls, raw_data: Any):
        return cls(raw_data)
    
class c_long(SimpleCdata):
    def __init__(self, value: int | None) -> None:
        super().__init__()
        self.value = value
        self.__type__ = 'l'
    
    def __repr__(self) -> str:
        return super().__repr__()

    def to_c(self) -> int | None:
        return self.value

    @classmethod
    def from_c(cls, raw_data: Any) -> Any:
        return cls(raw_data)

class c_char_p(SimpleCdata):
    def __init__(self, value: bytes | str | None = None) -> None:
        super().__init__()
        if isinstance(value, str):
            self.value = value.encode("utf-8")
        else:
            self.value = value

    def to_c(self) -> Any:
        return self.value

    @classmethod
    def from_c(cls, raw_data: Any):
        return cls(raw_data)

class void_ptr(SimpleCdata):
    def __init__(self, value: int | None = None) -> None:
        super().__init__()
        self.value = value
    def __repr__(self):
        return f"{type(self).__name__}(0x{self.value:x})" if self.value else f"{type(self).__name__}(NULL)"

    @classmethod
    def from_c(cls, raw_data: Any):
        return cls(raw_data)

class _CFuncPtr(object):
    def __init__(self, ptr: void_ptr | None = None) -> None:
        self._ptr = ptr
        self.argtypes: List[Any] = []
        self.restype: Any = None
    
    def __call__(self, *args: Any) -> Any:
        if self._ptr is None:
            raise ValueError("Function pointer is NULL")
        
        # Convert Python args to C representation
        c_args = _convert_args(self.argtypes, args)
        
        # Call the C function
        raw_result = call_function(self._ptr.value, c_args, self.restype)
        
        # Convert the result back to Python
        if self.restype is None:
            return None
        return _convert_result(self.restype, raw_result)


class LoadLibrary(object):
    def __init__(self, name: str | None = None, 
                 handle: int | None = None,
                 mode: int = RTLD_NOW) -> None:
        self._name = name

        if handle is None:
            self._handle = dlopen(self._name, mode)
        else:
            self._handle = handle 
            
        self._FuncPtr = _CFuncPtr
    
    def __repr__(self) -> str:
        return "<%s '%s', handle %x at %#x>" % \
               (self.__class__.__name__, self._name, self._handle, id(self))

    def __getattr__(self, name: str) -> _CFuncPtr:
        ptr = dlsym(self._handle, name)
        if not ptr:
            raise AttributeError(f"Function '{name}' not found in '{self._name}'")
        func = self._FuncPtr(void_ptr(ptr))
        setattr(self, name, func)  
        return func

    def __getitem__(self, name: str) -> _CFuncPtr:
        return getattr(self, name)

    def __del__(self) -> None:
        dclose(self._handle)

