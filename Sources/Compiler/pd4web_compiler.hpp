#pragma once

/*
    TODO: Update template files
    TODO: Implement support to templates
    TODO: Implement lua objects
*/

#include <functional>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <sys/stat.h>

#include <httplib.h>
#include <cxxopts.hpp>
#include <nlohmann/json.hpp>
#include <fkYAML/node.hpp>
#if defined(_WIN32)
#include <windows.h>
#endif

extern "C" {

#include <git2.h>
#include <tree_sitter/api.h>

const TSLanguage *tree_sitter_cpp(void);
const TSLanguage *tree_sitter_c(void);
}

#define PD4WEB_VERSION_MAJOR 3
#define PD4WEB_VERSION_MINOR 4
#define PD4WEB_VERSION_PATCH "2"

// use minimal version 3.12 of python
#define MIN_PYTHON_VERSION 12

#define PDLUA_VERSION "33df920d07edff00c493086d37b51f861c751ec5"
#define PDCMAKE_VERSION "v2.0.19"
#define THORVG_VERSION "v1.1.1"
#define PUREDATA_VERSION "0.56-5"
#define EMSDK_VERSION "6.0.8"

#define PYTHON_WINGET_VERSION "Python.Python.3.14"

using json = nlohmann::json;
using YamlNode = ::fkyaml::v0_4_2::basic_node<>;
namespace fs = std::filesystem;

// ──────────────────────────────────────────
class Pd4WebLogger {
  public:
    Pd4WebLogger(const char *name) {
        m_Name = name;
        std::cout << "[Enter] " << name << std::endl;
    }
    ~Pd4WebLogger() {
        std::cout << "[Exit] " << m_Name << std::endl;
    }

  private:
    std::string m_Name;
};

// #define PD4WEB_LOGGER_ENABLED
#if defined(PD4WEB_LOGGER_ENABLED)
#define PD4WEB_LOGGER() Pd4WebLogger pd4web_logger_##__LINE__(__FUNCTION__)
#else
#define PD4WEB_LOGGER()                                                                            \
    do {                                                                                           \
    } while (0)
#endif

// ──────────────────────────────────────────
enum class Pd4WebLogLevel {
    PD4WEB_WARNING = 0,
    PD4WEB_ERROR,
    PD4WEB_LOG1,
    PD4WEB_LOG2,
    PD4WEB_VERBOSE,
    PD4WEB_COMMAND_STDOUT,
};

// ──────────────────────────────────────────
struct PatchLine {
    enum PatchTokenType {
        DECLARE = 0,
        OBJ,
        CONNECTION,
        CANVAS,
        RESTORE,
        MSG,
        ARRAY,
        COORDS,
        FLOATATOM,
        SYMBOLATOM,
        LISTATOM,
        FLOAT,
        TEXT,
        INVALID
    };
    PatchTokenType Type = INVALID;
    std::string Line;
    std::vector<std::string> Tokens;

    bool Found = false;
    bool isAbstraction = false;
    bool isExtraExternal = false;
    bool isExternal = false;
    bool isLuaExternal = false;

    std::string Name;
    std::string Lib;
    std::string CloneAbs;
    bool InsideGraph = false;
};

// ──────────────────────────────────────────
struct Patch {
    fs::path PatchFile;
    fs::path PatchFolder;
    fs::path OutputFolder;
    fs::path Pd4WebFiles;
    fs::path Pd4WebRoot;

    std::string ProjectName;

    int MemorySize = 64;
    int Zoom = 2;
    std::vector<PatchLine> PatchLines;
    // std::vector<PatchLine> ExternalPatchLines;
    std::string PdVersion = PUREDATA_VERSION;

    json ExternalObjectsJson;

    // Objects
    std::vector<PatchLine> ExtraObjects;
    std::vector<PatchLine> ExternalObjects;
    std::vector<std::string> DeclaredPaths;
    std::vector<std::string> DeclaredLibs;
    std::vector<std::string> ValidObjectNames;
    std::vector<std::string> ValidLuaObjects;
    std::vector<std::string> ProcessedSubpatches;

    std::vector<fs::path> PdLuaFolderSearch;

    bool Midi;
    bool PdLua;
    bool LuaGuiObjects;
    bool RenderGui;
    bool IsSubpatch;
    unsigned Input;
    unsigned Output;
    unsigned Sr = 48000;
    unsigned TemplateId;

    std::weak_ptr<Patch> Father;
    std::vector<std::shared_ptr<Patch>> Childs;
    int printLevel = 1; // just to better debug info

    // Graphs
    int CanvasLevel = 0;
    std::vector<bool> CanvasGraphStack;
    int GraphCount = 0;
    std::vector<std::string> SubPatchNames;
    int Width = 0;
    int Height = 0;
    int MarginX = 0;
    int MarginY = 0;
    int FontSize = 10;
};

// ──────────────────────────────────────────
struct Library {
    std::string Name;
    std::string Source;
    std::string Developer;
    std::string Repository;
    std::string Version;
    std::string Url;
    bool ConfigureBeforeCheckObjects;
};

// ──────────────────────────────────────────
using Libraries = std::vector<Library>;

// ──────────────────────────────────────────
class Pd4Web {
  public:
    Pd4Web(const fs::path &pathHome = "");
    void parseArgs(int argc, char *argv[]);
    bool init();
    bool compilePatch();

    void setPatchFile(fs::path file) {
        m_PatchFile = file;
    };
    void setPd4WebRootFolder(fs::path root) {
        m_Pd4WebRoot = root;
        m_LibrarySearchRoots.clear();
        m_ConfiguredLibraryScans.clear();
        m_IndexedLuaLibraries.clear();
        m_DependencyLuaObjects.clear();
        m_DependencyLuaIndexBuilt = false;
    };
    void setInitialMemory(int memory) {
        m_Memory = memory;
    };
    void setPatchZoom(int zoom) {
        m_PatchZoom = zoom;
    };
    void setOutputFolder(std::string folder) {
        m_BuildFolder = folder;
    };
    void setTemplateId(int id) {
        m_TemplateId = id;
    };
    void setDebugMode(bool debug) {
        m_Debug = debug;
    };
    void setDevDebugMode(bool debug) {
        m_DevDebug = debug;
    };
    void setFailFast(bool failfast) {
        m_FailFast = failfast;
    };
    void setCleanBuild(bool clean) {
        m_CleanBuild = clean;
    }

    void disableGuiRender() {
        m_RenderGui = false;
    };

    void setExportES6Module(bool es6) {
        m_ExportES6Module = es6;
    }

    void setPrintCallback(std::function<void(const std::string &, Pd4WebLogLevel, int)> cb) {
        m_PrintCallback = cb;
    }

    // ("evnk",
    // "Register [E]xtra PdLua object that opens a [V]irtual [N]umber [K]eyboard on touch devices on
    // click. " "Accepts a comma-separated list.",
    // cxxopts::value<std::vector<std::string>>(NumberInput))

    void addVirtualNumberKeyboardObject(std::string objname) {
        m_NumberInput.push_back(objname);
    }

    void addVirtualTextKeyboardObject(std::string objname) {
        m_QwertyInput.push_back(objname);
    }

    void serverPatch(bool toggle, bool detached, fs::path folderToServer);
    bool checkPythonVersion();

    // Variables
  private:
    bool m_Init;
    bool m_Error;

    fs::path m_Pd4WebRoot;
    fs::path m_BuildFolder;
    fs::path m_PatchFile;

    unsigned int m_TemplateId = 0;
    bool m_Server = false;
    bool m_BypassUnsuported;
    bool m_Verbose;
    std::string m_PdVersion;
    std::string m_EmsdkVersion;
    bool m_ExportES6Module = false;
    bool m_Debug = false;
    bool m_DevDebug = false;
    bool m_FailFast = false;
    bool m_CleanBuild = false;
    int m_Memory = 128;
    bool m_UsingPlugdata = false;
    bool m_AttempToClear = false;

    unsigned m_ChnsOutCount;
    unsigned m_ChnsInCount;

    unsigned m_Fps;
    bool m_RenderGui = true;
    bool m_AutoTheme;
    float m_PatchZoom;
    bool m_PdLua;
    bool m_UsingMidi;
    bool m_inArray = false;
    std::vector<std::string> m_PdObjects;
    unsigned m_ServerPort = 8082;

    // Paths
    fs::path m_Cmake;
    fs::path m_EmsdkInstaller;
    fs::path m_Emcmake;
    fs::path m_Emcc;
    fs::path m_Emconfigure;
    fs::path m_Emmake;
    fs::path m_Ninja;
    fs::path m_Clang;
    fs::path m_NodeJs;
    fs::path m_PythonInterpreter;
    bool m_PythonWindowsNeedInstall;

    // Libraries
    YamlNode m_SourcesNode;
    YamlNode m_LibrariesNode;
    std::vector<std::string> m_DeclaredLibraries;
    std::vector<std::string> m_DeclaredPaths;
    TSParser *m_cppParser;
    TSParser *m_cParser;
    Libraries m_Libraries;
    std::unordered_map<std::string, std::vector<fs::path>> m_LibrarySearchRoots;
    std::unordered_set<std::string> m_ConfiguredLibraryScans;
    std::unordered_set<std::string> m_IndexedLuaLibraries;
    std::unordered_map<std::string, std::vector<fs::path>> m_DependencyLuaObjects;
    bool m_DependencyLuaIndexBuilt = false;

    // Gui Objects
    std::vector<std::string> m_NumberInput = {"l.floatatom", "l.nbx"};
    std::vector<std::string> m_QwertyInput = {"symbolatom", "listatom"};

    // print callback
    std::function<void(const std::string &, Pd4WebLogLevel, int)> m_PrintCallback;

  private:
    void validateArgs();
    void checkVersion();
    std::pair<int, std::string> fetchLatestRelease(const char *host, const char *path,
                                                   const httplib::Headers &headers);

    // Paths
    bool initPaths();
    std::string getEmsdkPath();
    bool checkAllPaths();
    bool getNinja();
    bool getCmakeBinary();
    bool getNode();

    // Git
    bool gitRepoExists(const fs::path &path);
    bool gitClone(const std::string &url, const fs::path &gitFolder, const std::string &tag);
    bool gitPull(std::string git, fs::path path);
    bool gitCheckout(std::string git, fs::path path, std::string tag);
    std::string getCurrentCommit(const fs::path &repoPath);
    bool isFileFromGitSubmodule(const fs::path &repoRoot, const fs::path &filePath);

    // Patch
    bool openPatch(std::shared_ptr<Patch> &Patch);
    bool processLine(std::shared_ptr<Patch> &p, PatchLine &pl, int lineIndex);
    bool processCanvasAtoms(std::shared_ptr<Patch> &p, PatchLine &pl);
    bool processSubpatch(std::shared_ptr<Patch> &f, std::shared_ptr<Patch> &p);
    fs::path getAbsPath(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    std::string getObjName(std::string &ObjToken);
    std::string getObjLib(std::string &ObjToken);

    bool processDeclareClass(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    bool processObjClass(std::shared_ptr<Patch> &Patch, PatchLine &pl);

    void isPdObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isLuaObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isExternalLibObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isAbstraction(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isMidiObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isCloneObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isFloatObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isDollarObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    void isExtraObj(std::shared_ptr<Patch> &Patch, PatchLine &pl);
    bool isUniqueObjFromLibrary(std::shared_ptr<Patch> &p, std::string &Obj);

    // process
    void updatePatchFile(std::shared_ptr<Patch> &p, bool mainPatch = false);
    bool processObjClone(std::shared_ptr<Patch> &p, PatchLine &pl);
    bool processObjAudioInOut(std::shared_ptr<Patch> &p, PatchLine &pl);

    // Libraries
    std::vector<std::string> GetLuaRequireFolder(const std::string &filePath);
    void loadObjectsJson(std::shared_ptr<Patch> &p);

    bool libIsSupported(std::string libName);
    bool downloadSupportedLib(std::string libName);
    bool getSupportedLibraries(std::shared_ptr<Patch> &Patch);
    bool configureLibraryForObjectScan(std::shared_ptr<Patch> &p, const std::string &Lib);
    std::vector<fs::path> getLibrarySearchRoots(std::shared_ptr<Patch> &p, const std::string &Lib);
    std::vector<fs::path> findDependencyLuaObjects(std::shared_ptr<Patch> &p,
                                                   const std::string &objectName);
    bool libsDownload(YamlNode node);
    std::vector<std::string> listObjectsInLibrary(std::shared_ptr<Patch> &p, std::string Lib);
    std::vector<std::string> listAbstractionsInLibrary(std::shared_ptr<Patch> &p, std::string Lib);
    std::vector<std::string> listLuaObjectsInLibrary(std::shared_ptr<Patch> &p, std::string Lib);

    bool findSetupFunction(std::string objName, std::string Lib);
    void processCallExpression(std::string &content, TSNode node,
                               std::vector<std::string> &objectNames,
                               std::vector<std::string> &setupNames,
                               std::vector<std::string> &setupSignatures);
    void treesitterCheckForSetupFunction(std::string &content, TSNode node,
                                         std::vector<std::string> &objectNames,
                                         std::vector<std::string> &setupNames,
                                         std::vector<std::string> &setupSignatures);
    std::vector<fs::path> findLuaObjects(std::shared_ptr<Patch> &Patch, fs::path Folder,
                                         PatchLine &pl);

    void configureProjectToCompile(std::shared_ptr<Patch> &p);
    void createConfigFile(std::shared_ptr<Patch> &p);
    void copyCmakeLibFiles(std::shared_ptr<Patch> &p, std::string Lib);
    void createMainCmake(std::shared_ptr<Patch> &p);
    void createExternalsCppFile(std::shared_ptr<Patch> &p);
    void copySources(std::shared_ptr<Patch> &p);
    void copyPdLua(const std::shared_ptr<Patch> &p);
    void copyLuaRequirements(std::shared_ptr<Patch> &p);

    void buildPatch(std::shared_ptr<Patch> &p);
    void createAppManifest(std::shared_ptr<Patch> &p);
    void copyExtraSources(std::shared_ptr<Patch> &p, fs::path buildDir);
    void updateTemplate(std::shared_ptr<Patch> &p);

    // html
    bool setHtmlTitle(const fs::path &path, const std::string &title);

    // Utils
    bool cmdInstallEmsdk();
    fs::path getHomeDir();
    std::string getCertFile();
    int execProcess(const std::string &command, std::vector<std::string> &args);
    std::string formatLibUrl(const std::string &format, const std::string &arg1,
                             const std::string &arg2);
    bool isNumber(const std::string &s);
    bool isNumberOrNumberSemicolon(const std::string &s);

    void print(std::string msg, enum Pd4WebLogLevel color = Pd4WebLogLevel::PD4WEB_LOG2,
               int level = 1);
    std::string readFile(const std::string &path);
    void writeFile(const std::string &path, const std::string &content);
    void replaceAll(std::string &str, const std::string &from, const std::string &to);
    void createVersionFile(std::shared_ptr<Patch> &p);
    void printVersion();
};
