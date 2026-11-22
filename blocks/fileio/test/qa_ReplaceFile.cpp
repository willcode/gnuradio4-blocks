#include <boost/ut.hpp>

#include <gnuradio-4.0/fileio/ReplaceFile.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

// Each case works in its own directory under the system temporary directory and removes it at the end.

namespace {

using namespace boost::ut;
using namespace std::string_literals;
using gr::blocks::fileio::replaceFile;

struct Workspace {
    std::filesystem::path dir;

    explicit Workspace(std::string_view testName) : dir(std::filesystem::temp_directory_path() / "qa_ReplaceFile" / testName) {
        std::error_code status;
        std::filesystem::remove_all(dir, status);
        std::filesystem::create_directories(dir, status);
    }
    ~Workspace() {
        std::error_code status;
        std::filesystem::permissions(dir, std::filesystem::perms::owner_all, std::filesystem::perm_options::add, status);
        std::filesystem::remove_all(dir, status);
    }
    Workspace(const Workspace&)            = delete;
    Workspace& operator=(const Workspace&) = delete;
    Workspace(Workspace&&)                 = delete;
    Workspace& operator=(Workspace&&)      = delete;
};

void writeText(const std::filesystem::path& path, std::string_view text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
}

[[nodiscard]] std::string readText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

[[nodiscard]] std::vector<std::string> entriesOf(const std::filesystem::path& dir) {
    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        names.push_back(entry.path().filename().string());
    }
    return names;
}

const suite<"replaceFile"> _replace = [] {
    "a replaced file holds the new text and nothing else"_test = [] {
        const Workspace             workspace{"shorter"};
        const std::filesystem::path target = workspace.dir / "doc.json";
        const std::string           before(100UZ, 'a');
        const std::string           after(10UZ, 'b');
        writeText(target, before);

        const auto replaced = replaceFile(target, after);
        expect(replaced.has_value()) << (replaced ? ""s : replaced.error().message);
        expect(eq(readText(target), after)) << "no byte of the longer old text remains";
        expect(entriesOf(workspace.dir) == std::vector<std::string>{"doc.json"}) << "no temporary is left beside it";
    };

#ifndef _WIN32 // a directory's write permission bits do not stop a create on Windows
    "a failed replace leaves the old file and no temporary"_test = [] {
        if (::geteuid() == 0) {
            return; // a directory's write permission does not bind the superuser
        }
        const Workspace             workspace{"read_only"};
        const std::filesystem::path target = workspace.dir / "doc.json";
        const std::string           before = "the previous document";
        writeText(target, before);
        std::filesystem::permissions(workspace.dir, std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write, std::filesystem::perm_options::remove);

        const auto replaced = replaceFile(target, "the next document");
        std::filesystem::permissions(workspace.dir, std::filesystem::perms::owner_write, std::filesystem::perm_options::add);

        expect(!replaced.has_value()) << "the replace is refused";
        expect(eq(readText(target), before)) << "the old bytes stay";
        expect(entriesOf(workspace.dir) == std::vector<std::string>{"doc.json"}) << "and nothing else is in the directory";
    };
#endif

    "a stale temporary does not block a replace"_test = [] {
        const Workspace             workspace{"stale"};
        const std::filesystem::path target = workspace.dir / "doc.json";
        writeText(target, "old");
        std::filesystem::path stale = target;
        stale += ".tmp";
        std::filesystem::create_directory(stale);

        const auto replaced = replaceFile(target, "new");
        expect(replaced.has_value()) << (replaced ? ""s : replaced.error().message);
        expect(eq(readText(target), "new"s));
        expect(std::filesystem::is_directory(stale)) << "the stale entry is left alone";
    };

#ifndef _WIN32 // there are no mode bits or umask on Windows
    "a new file gets a plain create's mode"_test = [] {
        const Workspace             workspace{"mode"};
        const ::mode_t              previous = ::umask(022);
        const std::filesystem::path plain    = workspace.dir / "plain";
        writeText(plain, "x");
        const std::filesystem::path fresh    = workspace.dir / "fresh";
        const auto                  replaced = replaceFile(fresh, "x");
        ::umask(previous);

        expect(fatal(replaced.has_value()));
        expect(std::filesystem::status(fresh).permissions() == std::filesystem::status(plain).permissions()) << "the umask applies as it does to any create";
    };

    "a replaced file keeps the permission bits of the old file"_test = [] {
        const Workspace             workspace{"mode_kept"};
        const ::mode_t              previous = ::umask(022);
        constexpr auto              bits     = std::filesystem::perms::owner_all | std::filesystem::perms::group_read | std::filesystem::perms::group_exec;
        const std::filesystem::path target   = workspace.dir / "doc.json";
        writeText(target, "old");
        std::filesystem::permissions(target, bits, std::filesystem::perm_options::replace);

        const auto replaced = replaceFile(target, "new");
        expect(replaced.has_value()) << (replaced ? ""s : replaced.error().message);
        expect(eq(readText(target), "new"s));
        expect(std::filesystem::status(target).permissions() == bits) << "the mode is the old file's, not a new create's";
        ::umask(previous);
    };
#endif

    "a name of the longest length a create accepts can be replaced"_test = [] {
        const Workspace             workspace{"long_name"};
        const std::filesystem::path target = workspace.dir / std::string(255UZ, 'n');
        {
            std::ofstream plain(target, std::ios::binary);
            if (!plain) {
                return; // this filesystem takes shorter names only
            }
        }
        const auto replaced = replaceFile(target, "new");
        expect(replaced.has_value()) << (replaced ? ""s : replaced.error().message);
        expect(eq(readText(target), "new"s));
        expect(entriesOf(workspace.dir) == std::vector<std::string>{target.filename().string()}) << "and no temporary is left";
    };

#ifndef _WIN32 // a symbolic link needs a privilege on Windows
    "a symbolic link at the path stays a link and the file it names is replaced"_test = [] {
        const Workspace             workspace{"link"};
        const std::filesystem::path real  = workspace.dir / "real";
        const std::filesystem::path links = workspace.dir / "links";
        std::filesystem::create_directories(real);
        std::filesystem::create_directories(links);
        const std::filesystem::path target = real / "doc.json";
        writeText(target, "old");
        std::filesystem::permissions(target, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
        std::filesystem::create_symlink(std::filesystem::path("..") / "real" / "doc.json", links / "inner");
        std::filesystem::create_symlink("inner", links / "outer");

        const auto replaced = replaceFile(links / "outer", "new");
        expect(replaced.has_value()) << (replaced ? ""s : replaced.error().message);
        expect(std::filesystem::is_symlink(links / "outer")) << "the link stays a link";
        expect(std::filesystem::is_symlink(links / "inner")) << "and so does the link it names";
        expect(eq(readText(target), "new"s)) << "the file at the end of the chain holds the new text";
        expect(std::filesystem::status(target).permissions() == (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write)) << "and keeps its mode";
        auto linkNames = entriesOf(links);
        std::ranges::sort(linkNames);
        expect(linkNames == std::vector<std::string>{"inner", "outer"}) << "no temporary is left beside the link";
        expect(entriesOf(real) == std::vector<std::string>{"doc.json"}) << "and none beside the file";
    };

    "a symbolic link that names nothing is refused and left as it was"_test = [] {
        const Workspace             workspace{"dangling"};
        const std::filesystem::path link = workspace.dir / "doc.json";
        std::filesystem::create_symlink("missing.json", link);

        const auto refused = replaceFile(link, "new");
        expect(!refused.has_value()) << "the replace is refused";
        expect(std::filesystem::is_symlink(link));
        expect(eq(std::filesystem::read_symlink(link).string(), "missing.json"s));
        expect(entriesOf(workspace.dir) == std::vector<std::string>{"doc.json"}) << "nothing is created beside it or under the name it holds";
    };
#endif

    "a failed rename leaves the target and no temporary"_test = [] {
        const Workspace             workspace{"rename"};
        const std::filesystem::path target = workspace.dir / "doc.json";
        std::filesystem::create_directory(target);
        writeText(target / "inside", "kept");

        const auto replaced = replaceFile(target, "new");
        expect(!replaced.has_value()) << "the replace is refused";
        expect(std::filesystem::is_directory(target));
        expect(eq(readText(target / "inside"), "kept"s));
        expect(entriesOf(workspace.dir) == std::vector<std::string>{"doc.json"});
    };
};

} // namespace

int main() { /* not needed for UT */ }
