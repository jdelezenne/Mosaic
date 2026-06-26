#include "PythonRuntime.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <Python.h>
#include <filesystem>

namespace Mosaic
{
    // Embedded 'mosaic' Python module
    static PyObject* mosaic_list_commands(PyObject*, PyObject*)
    {
        PyObject* list = PyList_New(0);
        auto* commandService = tryGetService<CommandService>();
        if (commandService == nullptr)
        {
            return list;
        }
        auto* registry = commandService->getRegistry();
        if (registry == nullptr)
        {
            return list;
        }
        for (auto const* cmd : registry->getAllCommands())
        {
            if (cmd != nullptr)
            {
                PyObject* s = PyUnicode_FromString(cmd->id.asPointer());
                if (s != nullptr)
                {
                    PyList_Append(list, s);
                    Py_DECREF(s);
                }
            }
        }
        return list;
    }

    static PyObject* mosaic_run_command(PyObject*, PyObject* argsTuple)
    {
        char const* id = nullptr;
        PyObject* argsList = nullptr;
        if (!PyArg_ParseTuple(argsTuple, "s|O", &id, &argsList))
        {
            Py_RETURN_FALSE;
        }

        Vector<String> argsVec;
        if (argsList != nullptr && PyList_Check(argsList))
        {
            Py_ssize_t const n = PyList_Size(argsList);

            for (Py_ssize_t i = 0; i < n; ++i)
            {
                PyObject* item = PyList_GetItem(argsList, i);
                if (PyUnicode_Check(item))
                {
                    PyObject* bytes = PyUnicode_AsUTF8String(item);

                    if (bytes != nullptr)
                    {
                        char const* c = PyBytes_AsString(bytes);
                        if (c != nullptr)
                        {
                            argsVec.emplaceLast(c);
                        }
                        Py_DECREF(bytes);
                    }
                }
            }
        }

        auto* commandService = tryGetService<CommandService>();
        if (commandService == nullptr)
        {
            Py_RETURN_FALSE;
        }
        bool const ok = commandService->executeCommand(id != nullptr ? id : "", argsVec);
        if (ok)
        {
            Py_RETURN_TRUE;
        }
        Py_RETURN_FALSE;
    }

    static PyMethodDef MosaicMethods[] = {
        {"list_commands", mosaic_list_commands, METH_NOARGS, "List Mosaic command IDs."},
        {"run_command", mosaic_run_command, METH_VARARGS, "Run a command by id with optional args list."},
        {nullptr, nullptr, 0, nullptr},
    };

    static struct PyModuleDef MosaicModuleDef{
        PyModuleDef_HEAD_INIT,
        "mosaic",
        "Mosaic embedded API",
        -1,
        MosaicMethods,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
    };

    static PyObject* PyInit_mosaic()
    {
        return PyModule_Create(&MosaicModuleDef);
    }

    bool PythonRuntime::initialize()
    {
        std::lock_guard<std::mutex> lock(initMutex);
        if (initialized)
        {
            return true;
        }

        // Register embedded module before interpreter init
        PyImport_AppendInittab("mosaic", &PyInit_mosaic);
        Py_Initialize();
        if (Py_IsInitialized() == 0)
        {
            MOSAIC_LOG_ERROR("Python", "Failed to initialize CPython runtime");
            return false;
        }

        // Pre-import mosaic and inject into builtins and __main__ for convenience
        if (PyObject* mosaicMod = PyImport_ImportModule("mosaic"))
        {
            if (PyObject* builtins = PyEval_GetBuiltins())
            {
                PyDict_SetItemString(builtins, "mosaic", mosaicMod);
            }

            if (PyObject* mainModule = PyImport_AddModule("__main__"))
            {
                PyObject* globals = PyModule_GetDict(mainModule);
                if (globals != nullptr)
                {
                    PyDict_SetItemString(globals, "mosaic", mosaicMod);
                }
            }
            Py_DECREF(mosaicMod);
        }

        initialized = true;
        MOSAIC_LOG_INFO("Python", "Python runtime initialized");
        return true;
    }

    void PythonRuntime::finalize()
    {
        std::lock_guard<std::mutex> lock(initMutex);
        if (!initialized)
        {
            return;
        }

        if (Py_IsInitialized() != 0)
        {
            Py_Finalize();
        }

        initialized = false;
        MOSAIC_LOG_INFO("Python", "Python runtime finalized");
    }

    Vector<String> PythonRuntime::listCommands() const
    {
        Vector<String> result;
        auto* commandService = tryGetService<CommandService>();

        if (commandService == nullptr)
        {
            return result;
        }

        auto* registry = commandService->getRegistry();
        if (registry == nullptr)
        {
            return result;
        }

        for (auto const* cmd : registry->getAllCommands())
        {
            if (cmd != nullptr)
            {
                result.emplaceLast(cmd->id);
            }
        }

        return result;
    }

    bool PythonRuntime::runCommand(String const& id, Vector<String> const& args) const
    {
        auto* commandService = tryGetService<CommandService>();
        if (commandService == nullptr)
        {
            return false;
        }

        return commandService->executeCommand(id, args);
    }

    Vector<PythonRuntime::TypeSummary> PythonRuntime::listTypes() const
    {
        Vector<TypeSummary> types;
        auto& registry = TypeRegistry::get();

        for (auto const* td : registry.getAllTypes())
        {
            if (td == nullptr)
            {
                continue;
            }

            TypeSummary s;
            s.qualifiedName = td->qualifiedName;
            s.typeId = td->typeId.value;
            s.isEnum = td->isEnum();
            s.isClass = td->isClass();
            types.emplaceLast(std::move(s));
        }

        return types;
    }

    bool PythonRuntime::executeScriptsIn(String const& directoryPath)
    {
        if (directoryPath.isEmpty())
        {
            return false;
        }

        if (Py_IsInitialized() == 0)
        {
            return false;
        }

        // Prevent recursion if content scripts trigger re-entry
        static bool executingContent = false;
        if (executingContent)
        {
            return false;
        }
        executingContent = true;

        // Add directory to sys.path
        PyObject* sysPath = PySys_GetObject("path");
        if (sysPath != nullptr)
        {
            PyObject* dir = PyUnicode_FromString(directoryPath.asPointer());
            if (dir != nullptr)
            {
                PyList_Append(sysPath, dir);
                Py_DECREF(dir);
            }
        }

        // Execute all .py files in the directory (best-effort)
        try
        {
            for (std::filesystem::directory_iterator iter(directoryPath.stdString()), end; iter != end; ++iter)
            {
                std::filesystem::directory_entry const& entry = *iter;
                if (!entry.is_regular_file())
                {
                    continue;
                }
                if (entry.path().extension() == ".py")
                {
                    String const filePath = entry.path().string();
                    FILE* fp = fopen(filePath.asPointer(), "r");

                    if (fp != nullptr)
                    {
                        MOSAIC_LOG_INFO("Python", "Executing {}", filePath);
                        PyRun_SimpleFile(fp, filePath.asPointer());
                        fclose(fp);
                    }
                }
            }
        }
        catch (...)
        {
            executingContent = false;
            return false;
        }

        executingContent = false;
        return true;
    }

    bool PythonRuntime::exec(String const& code, String& stdoutText, String& stderrText)
    {
        if (Py_IsInitialized() == 0)
        {
            return false;
        }

        PyObject* mainModule = PyImport_AddModule("__main__");
        if (mainModule == nullptr)
        {
            return false;
        }
        PyObject* globals = PyModule_GetDict(mainModule);

        // Redirect stdout/stderr
        PyObject* sysModule = PyImport_ImportModule("sys");
        if (sysModule == nullptr)
        {
            return false;
        }
        PyObject* ioModule = PyImport_ImportModule("io");
        if (ioModule == nullptr)
        {
            Py_DECREF(sysModule);
            return false;
        }
        PyObject* stringIOClass = PyObject_GetAttrString(ioModule, "StringIO");
        if (stringIOClass == nullptr)
        {
            Py_DECREF(ioModule);
            Py_DECREF(sysModule);
            return false;
        }

        PyObject* stdoutBuffer = PyObject_CallObject(stringIOClass, nullptr);
        PyObject* stderrBuffer = PyObject_CallObject(stringIOClass, nullptr);
        if (stdoutBuffer == nullptr || stderrBuffer == nullptr)
        {
            Py_XDECREF(stdoutBuffer);
            Py_XDECREF(stderrBuffer);
            Py_DECREF(stringIOClass);
            Py_DECREF(ioModule);
            Py_DECREF(sysModule);
            return false;
        }

        PyObject* oldStdout = PyObject_GetAttrString(sysModule, "stdout");
        PyObject* oldStderr = PyObject_GetAttrString(sysModule, "stderr");
        PyObject_SetAttrString(sysModule, "stdout", stdoutBuffer);
        PyObject_SetAttrString(sysModule, "stderr", stderrBuffer);

        bool ok = true;
        PyObject* res = PyRun_StringFlags(code.asPointer(), Py_file_input, globals, globals, nullptr);
        if (res == nullptr)
        {
            ok = false;
            PyErr_Print();
        }
        else
        {
            Py_DECREF(res);
        }

        // Read buffers
        auto readBuffer = [](PyObject* buffer) -> String
        {
            String text;
            PyObject* getValue = PyObject_CallMethod(buffer, "getvalue", nullptr);
            if (getValue != nullptr)
            {
                if (PyUnicode_Check(getValue))
                {
                    PyObject* bytes = PyUnicode_AsUTF8String(getValue);

                    if (bytes != nullptr)
                    {
                        char const* c = PyBytes_AsString(bytes);
                        if (c != nullptr)
                        {
                            text = c;
                        }
                        Py_DECREF(bytes);
                    }
                }
                Py_DECREF(getValue);
            }

            return text;
        };

        stdoutText = readBuffer(stdoutBuffer);
        stderrText = readBuffer(stderrBuffer);

        // Restore
        PyObject_SetAttrString(sysModule, "stdout", oldStdout);
        PyObject_SetAttrString(sysModule, "stderr", oldStderr);
        Py_DECREF(oldStdout);
        Py_DECREF(oldStderr);
        Py_DECREF(stdoutBuffer);
        Py_DECREF(stderrBuffer);
        Py_DECREF(stringIOClass);
        Py_DECREF(ioModule);
        Py_DECREF(sysModule);

        return ok;
    }
}
