#include "pd4web_compiler.hpp"

#include <stdexcept>

Pd4Web::Pd4Web(const fs::path &pathHome) {
    m_Init = false;
    m_Error = false;
    if (fs::exists(pathHome)) {
        m_Pd4WebRoot = pathHome;
        fs::path Pd4WebFiles = fs::path(m_Pd4WebRoot) / "Pd4Web";
        if (!fs::exists(Pd4WebFiles)) {
            print("Pd4Web files do not exist: " + Pd4WebFiles.string() +
                  ". They must exist to proceed with compilation.");
            exit(-1);
        }
    }
}

// ─────────────────────────────────────
#if !defined(__APPLE__)
std::pair<int, std::string> Pd4Web::fetchLatestRelease(const char *host, const char *path,
                                                       const httplib::Headers &headers) {
    httplib::SSLClient client(host, 443);
    if (!client.is_valid()) {
        throw std::runtime_error("Could not create the GitHub TLS client");
    }

    client.set_follow_location(true);
    client.set_connection_timeout(10);
    client.set_read_timeout(10);
    client.set_ca_cert_path(getCertFile());

    auto response = client.Get(path, headers);
    if (!response) {
        throw std::runtime_error(httplib::to_string(response.error()));
    }
    return {response->status, std::move(response->body)};
}
#endif

// ─────────────────────────────────────
void Pd4Web::checkVersion() {
    try {
        const httplib::Headers headers{
            {"User-Agent", "pd4web"},
            {"Accept", "application/vnd.github+json"},
            {"X-GitHub-Api-Version", "2026-03-10"},
        };
        const auto [status, body] = fetchLatestRelease(
            "api.github.com", "/repos/charlesneimog/pd4web/releases/latest", headers);
        if (status != httplib::StatusCode::OK_200) {
            print("GitHub returned HTTP " + std::to_string(status) + " during the version check",
                  Pd4WebLogLevel::PD4WEB_WARNING);
            return;
        }

        const auto release = json::parse(body);
        const auto tag = release.find("tag_name");
        if (tag == release.end() || !tag->is_string()) {
            print("GitHub returned no release tag during the version check",
                  Pd4WebLogLevel::PD4WEB_WARNING);
            return;
        }

        const std::string currentVersion = "v" + std::to_string(PD4WEB_VERSION_MAJOR) + "." +
                                           std::to_string(PD4WEB_VERSION_MINOR) + "." +
                                           PD4WEB_VERSION_PATCH;
        const auto &latestVersion = tag->get_ref<const std::string &>();
        if (latestVersion == currentVersion) {
            print("Pd4Web is up to date (" + currentVersion + ")");
        } else {
            print("Installed Pd4Web version is " + currentVersion + ". Latest release is " +
                      latestVersion,
                  Pd4WebLogLevel::PD4WEB_WARNING);
        }
    } catch (const std::exception &error) {
        print(std::string("Could not check for a Pd4Web update (") + error.what() + ")",
              Pd4WebLogLevel::PD4WEB_WARNING);
    }
}

// ─────────────────────────────────────
bool Pd4Web::init() {
    print("Initializing pd4web", Pd4WebLogLevel::PD4WEB_LOG1);

    if (fs::exists(m_Pd4WebRoot)) {
        fs::path Pd4WebFiles = fs::path(m_Pd4WebRoot) / "Pd4Web";
        if (!fs::exists(Pd4WebFiles)) {
            print("Pd4Web files do not exist: " + Pd4WebFiles.string() +
                  ". They must exist to proceed with compilation.");
            return false;
        }
    }

    // libgit2
    git_libgit2_init();

#if defined(_WIN32)
    const std::string pythonManualInstallMsg =
        "winget is not installed. Download Python from "
        "https://www.python.org/downloads/release/python-3144/.";

    std::string pythonid = PYTHON_WINGET_VERSION;
    size_t firstDot = pythonid.find('.');
    size_t lastDot = pythonid.rfind('.');
    std::string majorVersion = pythonid.substr(lastDot - 1, 1); // "3"
    std::string minorVersion = pythonid.substr(lastDot + 1);    // "14"
    std::string pythonfolder = "Python" + majorVersion + minorVersion;
    const char *localAppData = std::getenv("LOCALAPPDATA");
    fs::path pythonFsPath =
        fs::path(localAppData) / "Programs" / "Python" / pythonfolder / "python.exe";

    m_PythonInterpreter = pythonFsPath;

    if (!fs::exists(m_PythonInterpreter)) {
        m_PythonWindowsNeedInstall = true;
        print("Installing Python First", Pd4WebLogLevel::PD4WEB_LOG2);
        char wingetPath[MAX_PATH];
        DWORD len = SearchPathA(nullptr, "winget.exe", nullptr, MAX_PATH, wingetPath, nullptr);
        if (len == 0) {
            print(pythonManualInstallMsg, Pd4WebLogLevel::PD4WEB_ERROR);
            return false;
        }
        std::string wingetExe = (len > 0) ? std::string(wingetPath) : "winget";
        std::vector<std::string> wingetCheckCmd = {"install",
                                                   "-e",
                                                   std::string("--id=") + PYTHON_WINGET_VERSION,
                                                   "--accept-source-agreements",
                                                   "--accept-package-agreements",
                                                   "--source",
                                                   "winget"};

        int wingetResult = execProcess(wingetExe, wingetCheckCmd);
        if (wingetResult != 0) {
            print("Failed to install Python via winget. Please install Python manually! Go to "
                  "https://www.python.org/downloads/",
                  Pd4WebLogLevel::PD4WEB_ERROR);
            return false;
        }
        print("Python installed successfully via winget.", Pd4WebLogLevel::PD4WEB_LOG2);
        if (fs::exists(m_PythonInterpreter)) {
            std::vector<std::string> pipInstallCmd = {"-m", "pip", "install", "certifi"};
            int pipResult = execProcess(m_PythonInterpreter.string(), pipInstallCmd);
            if (pipResult != 0) {
                print("Failed to install certifi package via pip. SSL connections may fail.",
                      Pd4WebLogLevel::PD4WEB_WARNING);
            } else {
                print("certifi package installed successfully.", Pd4WebLogLevel::PD4WEB_LOG2);
            }
        } else {
            print("Failed to install Python.", Pd4WebLogLevel::PD4WEB_ERROR);
            return false;
        }
    } else {
        print("Python installation appears valid.", Pd4WebLogLevel::PD4WEB_LOG2);
    }

    if (m_PythonInterpreter.empty()) {
        print("Python interpreter path is empty after detection. Please install Python manually. "
              "Go to https://www.python.org/downloads/",
              Pd4WebLogLevel::PD4WEB_ERROR);
        return false;
    }

    print("Python interpreter found at: " + m_PythonInterpreter.string(),
          Pd4WebLogLevel::PD4WEB_LOG2);

#endif
    if (!checkPythonVersion()) {
        return false;
    }

    checkVersion();

    // TODO: in here, I must read the versions from the version.yaml

    // libtree-sitter
    m_cppParser = ts_parser_new();
    m_cParser = ts_parser_new();
    ts_parser_set_language(m_cppParser, tree_sitter_cpp());
    ts_parser_set_language(m_cParser, tree_sitter_c());

    // clone emscripten and pd
    print("Checking emsdk", Pd4WebLogLevel::PD4WEB_LOG2);
    bool ok = gitClone("https://github.com/emscripten-core/emsdk.git", "emsdk", EMSDK_VERSION);
    if (!ok) {
        return false;
    }

    // clone pure-data
    print("Checking pure-data", Pd4WebLogLevel::PD4WEB_LOG2);
    ok = gitClone("https://github.com/pure-data/pure-data.git", "pure-data", PUREDATA_VERSION);
    if (!ok) {
        return false;
    }

    // clone pd-lua
    ok = gitClone("https://github.com/EL-LOCUS-SOLUS/pd-lua.git", "pdlua", PDLUA_VERSION);
    if (!ok) {
        print("Failed to clone pd-lua", Pd4WebLogLevel::PD4WEB_ERROR);
        return false;
    }

    // clone pd.cmake
    ok = gitClone("https://github.com/pure-data/pd.cmake.git", "pd.cmake", PDCMAKE_VERSION);
    if (!ok) {
        print("Failed to clone pd.cmake", Pd4WebLogLevel::PD4WEB_ERROR);
        return false;
    }

    // ThorVG (the renderer API is pinned to 1.1.0).
    ok = gitClone("https://github.com/thorvg/thorvg.git", "thorvg", THORVG_VERSION);

    if (!ok) {
        print("Failed to clone ThorVG", Pd4WebLogLevel::PD4WEB_ERROR);
        return false;
    }

    // install emscripten
    print("Initializing paths", Pd4WebLogLevel::PD4WEB_LOG2);
    ok = initPaths();
    if (!ok) {
        print("Failed to initialize paths", Pd4WebLogLevel::PD4WEB_ERROR);
        return false;
    }

    // install emscripten
    ok = cmdInstallEmsdk();
    if (!ok) {
        return false;
    }

    // check all paths
    ok = checkAllPaths();
    if (!ok) {
        return false;
    }

    m_Init = true;
    m_Error = false;
    print("Pd4Web initialized successfully", Pd4WebLogLevel::PD4WEB_LOG1);
    return true;
}

// ─────────────────────────────────────
void Pd4Web::validateArgs() {
    if (!fs::exists(m_PatchFile)) {
        print("Patch file " + m_PatchFile.string() + " not found", Pd4WebLogLevel::PD4WEB_ERROR);
        return;
    }

    if (!(m_TemplateId >= 0 && m_TemplateId <= 5)) {
        print("Invalid template id, must be between 0 and 5", Pd4WebLogLevel::PD4WEB_ERROR);
        return;
    }

    if (!(m_Memory >= 4 && m_TemplateId <= 2048)) {
        print("Invalid memory value, must be between 4 and 2048mb", Pd4WebLogLevel::PD4WEB_ERROR);
        return;
    }
    return;
}

// ─────────────────────────────────────
void Pd4Web::parseArgs(int argc, char *argv[]) {
    cxxopts::Options options("pd4web", "pd4web compiles PureData patches with external objects for "
                                       "Wasm, allowing to run entire patches in web browsers.\n");

    bool failFast = false;

    std::vector<std::string> NumberInput = {};
    std::vector<std::string> QwertyInput = {};

    // clang-format off
    options.add_options()
        // help
        ("help", "Print this usage.")
        ("version", "Print current version and exit.")

        // patch
        ("patch_file", 
            "Patch file to be compiled.", 
            cxxopts::value<fs::path>(m_PatchFile))

        // Configuration of Compiler
        ("pd4web-root", 
            "Pd4Web root folder, must have a Pd4Web folder inside it will all source code and resources of pd4web",
            cxxopts::value<fs::path>(m_Pd4WebRoot))

        // Configuration of Pd4Web
        ("m,initial-memory", 
            "Initial memory size (in MB).", 
            cxxopts::value<int>(m_Memory)->default_value("32"))

        ("z,patch-zoom",
            "Set the patch zoom level.",
            cxxopts::value<float>(m_PatchZoom)->default_value("2"))

        ("o,output-folder", 
            "Output folder. (default: Same as the patch being compiled)", 
            cxxopts::value<fs::path>(m_BuildFolder))

        ("c,clear-before-compile", 
            "Clear the folder WebPatch and Pd4Web before compile",
            cxxopts::value<bool>(m_CleanBuild)->default_value("false"))

        ("t,template-id", 
            "Set template id check https://charlesneimog.github.io/pd4web/patch/templates/.",
            cxxopts::value<unsigned>(m_TemplateId)->default_value("0"))

        ("s,server",
            "After compilation, start a server for the given <Patch>. If no <Patch> is provided, serve the current folder.",
            cxxopts::value<bool>(m_Server)->default_value("false"))

        ("evnk",
            "Register [E]xtra PdLua object that opens a [V]irtual [N]umber [K]eyboard on touch devices on click. "
            "Accepts a comma-separated list.",
            cxxopts::value<std::vector<std::string>>(NumberInput))

        ("evtk",
            "Register [E]xtra PdLua object that open a [V]irtual [T]ext [K]eyboard on touch devices on click. "
            "Accepts a comma-separated list.",
            cxxopts::value<std::vector<std::string>>(QwertyInput))

        ("port",
            "Server Port to be used with --server",
            cxxopts::value<unsigned>(m_ServerPort)->default_value("8082"))

        ("export-es6-module",
            "Export Pd4WebModule as an ES6 module, enabling native import/export, better TypeScript support.",
            cxxopts::value<bool>(m_ExportES6Module)->default_value("false"))

        ("nogui", "Disable GUI interface.")

        ("plugdata", "If the patch was developed using PlugData, always use this flag.", 
            cxxopts::value<bool>(m_UsingPlugdata)->default_value("false"))

        ("debug", "Activate debug compilation (faster compilation, slower and more error info execution).", 
            cxxopts::value<bool>(m_Debug)->default_value("false"))

        ("devdebug", "Activate development debug compilation.", 
            cxxopts::value<bool>(m_DevDebug)->default_value("false"))

        ("failfast", "Fail on first error message.",
            cxxopts::value<bool>(failFast)->default_value("true"));

    // clang-format on
    options.parse_positional({"patch_file"});
    auto result = options.parse(argc, argv);

    bool disableGui = result.count("nogui") > 0;
    m_RenderGui = !disableGui;
    m_FailFast = failFast;

    if (result.count("help")) {
        options.set_width(120);
        std::cout << options.help() << "\n";
        exit(0);
    }

    if (result.count("version")) {
        printVersion();
        exit(0);
    }

    if (m_Server && m_PatchFile.empty()) {
        fs::path current = fs::current_path();
        serverPatch(true, false, current);
        exit(0);
    }

    m_NumberInput.insert(m_NumberInput.end(), NumberInput.begin(), NumberInput.end());
    m_QwertyInput.insert(m_QwertyInput.end(), QwertyInput.begin(), QwertyInput.end());

    validateArgs();
    if (!m_BuildFolder.string().empty()) {
        fs::create_directories(m_BuildFolder);
    }
}
