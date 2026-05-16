import sys, logging, unittest
import tinyctypes

class RaiseLogHandler(logging.StreamHandler):
    def handle(self, record):
        super().handle(record)
        raise RuntimeError("was expecting no log messages")

class TestSimpleOp(unittest.TestCase):
    def test_load_lib(self):
        file: str = "test/libtest.so"
        c = tinyctypes.LoadLibrary(file)

        print (c)
    
    def test_simple_call(self):
        file: str = "test/libtest.so"
        c = tinyctypes.LoadLibrary(file)

        fib = c["_fib"]
        fib.argtypes = [tinyctypes.c_int]
        fib.restype = tinyctypes.c_int

        res = fib(tinyctypes.c_int(5))

        self.assertEqual(res.value, 5)

if __name__ == "__main__":
    verbosity = sum(
        arg.count("v") for arg in sys.argv if all(c == "v" for c in arg.lstrip("-"))
    )
    verbosity += sys.argv.count("--verbose")

    if verbosity >= 2:
        logging.basicConfig(level=logging.DEBUG)

    raise_log_handler = RaiseLogHandler()
    raise_log_handler.setLevel(logging.ERROR)
    logging.getLogger().addHandler(raise_log_handler)

    unittest.main()