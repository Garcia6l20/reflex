#pragma once

#include <reflex/qt/moc/json.hpp>
#include <reflex/qt/moc/module.hpp>
#include <reflex/serde/json.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace reflex::qt::moc
{
/** @brief how the exporter spells the header a class lives in
 *
 * `qmltyperegistrar` writes `#if __has_include(<inputFile>)` into its generated
 * registration, so `inputFile` has to resolve as an angled include from the
 * compile line that builds that file.
 *
 * @ref include_roots names the include directories a consumer will pass, and is
 * what makes the spelling short and relocatable: `include_roots = {"include"}`
 * turns `/src/app/include/app/thing.hpp` into `app/thing.hpp`. With no root
 * matching, the spelling is the absolute path of the header.
 *
 * @ref compile_dir is the directory the compiler ran in. A build that compiles
 * with relative paths - ninja does - leaves relative paths in
 * `std::source_location::file_name()`, and the binary carries nothing else, so
 * that directory cannot be recovered from the binary and is an input. It is
 * required exactly when a recorded path is relative; a build that compiles with
 * absolute paths needs none. A header that does not exist once resolved is an
 * error rather than a guess either way.
 *
 * @ref namespace_header is where @ref write_metatypes puts the declarations
 * @ref format_namespaces writes. The document names it as the header of each
 * published namespace, so the generated registration includes it.
 */
struct options
{
  std::vector<std::filesystem::path> include_roots{};
  std::filesystem::path              compile_dir{};
  std::filesystem::path              namespace_header{};
};

namespace detail
{
/** @brief @p file as the compiler's path, rooted at @ref options::compile_dir */
inline auto resolved_source(std::filesystem::path const& file, options const& opts)
    -> std::filesystem::path
{
  if(file.is_absolute() or opts.compile_dir.empty())
  {
    return file;
  }
  return opts.compile_dir / file;
}

/** @brief @p file as an angled include, relative to the shortest matching root */
inline auto include_spelling_of(std::filesystem::path const& file, options const& opts)
    -> std::string
{
  std::error_code error;
  const auto      rooted   = resolved_source(file, opts);
  const auto      absolute = std::filesystem::weakly_canonical(rooted, error);
  const auto&     source   = error ? rooted : absolute;
  std::string     best;

  for(auto const& root : opts.include_roots)
  {
    const auto canonical = std::filesystem::weakly_canonical(root, error);
    const auto relative  = source.lexically_relative(error ? root : canonical);
    if(relative.empty() or *relative.begin() == "..")
    {
      continue;
    }
    if(const auto spelling = relative.generic_string();
       best.empty() or spelling.size() < best.size())
    {
      best = spelling;
    }
  }
  return best.empty() ? source.generic_string() : best;
}

/** @brief the file declaring @p R, as the compiler recorded it */
consteval auto source_of(meta::info R) -> const char*
{
  return std::define_static_string(std::string_view{source_location_of(R).file_name()});
}

/** @brief the @ref qt::detail::enum_scope @p Scope as C++ source */
consteval auto spelled_scope(meta::info Scope) -> std::string
{
  const auto  arguments = template_arguments_of(Scope);
  std::string infos;
  for(auto s : template_arguments_of(arguments[0]))
  {
    infos += infos.empty() ? "\"" : ", \"";
    for(char c : *extract<constant_string>(s))
    {
      infos += c == '"' or c == '\\' ? std::string{'\\', c} : c == '\n' ? "\\n" : std::string{c};
    }
    infos += '"';
  }
  std::string spelled =
      "::reflex::qt::detail::enum_scope<::reflex::qt::detail::class_info_list<" + infos + ">";
  for(auto e : arguments | std::views::drop(1))
  {
    spelled += ", ::" + qt::detail::qualified_name_of(qt::detail::enum_declaration_of(e));
  }
  return spelled + ">";
}

/** @brief whether @p Module exposes a namespace */
template <typename Module>
constexpr bool exposes_namespace =
    std::ranges::any_of(exposed_types<Module>, qt::detail::is_enum_scope);

/** @brief writes @p text to @p output; false after a message on stderr */
inline auto write_text(std::filesystem::path const& output, std::string_view text) -> bool
{
  std::ofstream stream(output);
  stream << text;
  stream.close();
  if(not stream)
  {
    std::println(stderr, "cannot write {}: {}", output.string(), std::strerror(errno));
    return false;
  }
  return true;
}
} // namespace detail

/** @brief the metatypes document describing every class @p Module exposes
 *
 * One entry per header, in the order the module body first reached it, which is
 * the shape `moc --collect-json` produces and `qmltyperegistrar` consumes.
 */
template <typename Module> auto metatypes_of(options const& opts = {}) -> std::vector<filemeta_data>
{
  std::vector<filemeta_data> files;

  template for(constexpr auto t : exposed_types<Module>)
  {
    constexpr auto source = detail::source_of(detail::declarations_of(t).front());

    const bool generated = qt::detail::is_enum_scope(t) and not opts.namespace_header.empty();
    const auto input     = generated
                               ? std::filesystem::absolute(opts.namespace_header).generic_string()
                               : detail::include_spelling_of(std::filesystem::path{source}, opts);
    const auto found = std::ranges::find_if(
        files, [&input](filemeta_data const& f) { return f.inputFile == input; });

    filemeta_data& file =
        found == files.end() ? files.emplace_back(filemeta_data{{}, input, output_revision})
                             : *found;
    file.classes.push_back(describe<typename[:t:]>());
  }
  return files;
}

/** @brief a header that gives each published namespace of @p Module its `staticMetaObject`
 *
 * The registration `qmltyperegistrar` generates takes `&ns::staticMetaObject`,
 * a variable `Q_NAMESPACE` declares and reflection cannot.
 */
template <typename Module> auto format_namespaces(options const& opts = {}) -> std::string
{
  std::vector<std::string> includes;
  std::string              declarations;

  template for(constexpr auto t : exposed_types<Module>)
  {
    if constexpr(qt::detail::is_enum_scope(t))
    {
      constexpr auto name = std::define_static_string(qt::detail::published_class_name_of(t));
      constexpr auto type = std::define_static_string(detail::spelled_scope(t));

      template for(constexpr auto d : std::define_static_array(detail::declarations_of(t)))
      {
        const auto spelled = detail::include_spelling_of(detail::source_of(d), opts);
        if(not std::ranges::contains(includes, spelled))
        {
          includes.push_back(spelled);
        }
      }
      declarations += std::format("\nnamespace {}\n{{\n"
                                  "static constexpr const QMetaObject& staticMetaObject =\n"
                                  "    {}::staticMetaObject;\n}}\n",
                                  name,
                                  type);
    }
  }

  std::string out = "#pragma once\n\n#include <reflex/qt.hpp>\n";
  for(auto const& include : includes)
  {
    out += std::format("#include <{}>\n", include);
  }
  return out + declarations;
}

/** @brief a header the options do not pin to a file, and why */
struct unresolved_source
{
  std::string path;
  std::string reason;
};

/** @brief the headers @p Module exposes that @p opts does not pin to a file
 *
 * Two ways to be unpinned: the compiler recorded a relative path and
 * @ref options::compile_dir is empty, so only the process' working directory
 * could complete it; or the completed path names nothing. Either way the
 * document would carry a spelling no consumer can include.
 */
template <typename Module> auto unresolved_sources(options const& opts = {})
    -> std::vector<unresolved_source>
{
  std::vector<unresolved_source> missing;

  const auto seen = [&missing](std::string_view path)
  {
    return std::ranges::any_of(missing, [path](auto const& m) { return m.path == path; });
  };

  const auto check = [&](std::filesystem::path const& recorded)
  {
    if(not recorded.is_absolute() and opts.compile_dir.empty())
    {
      if(const auto printed = recorded.generic_string(); not seen(printed))
      {
        missing.push_back({printed, "the compiler recorded a relative path, pass -C <the "
                                    "directory the compiler ran in>"});
      }
      return;
    }

    const auto resolved = detail::resolved_source(recorded, opts);
    if(const auto printed = resolved.generic_string();
       not std::filesystem::exists(resolved) and not seen(printed))
    {
      missing.push_back({printed, "no such file"});
    }
  };

  template for(constexpr auto t : exposed_types<Module>)
  {
    template for(constexpr auto d : std::define_static_array(detail::declarations_of(t)))
    {
      check(detail::source_of(d));
    }
  }
  return missing;
}

namespace detail
{
/** @brief reports on stderr what keeps the document from being written; true when something does */
template <typename Module> auto report_unresolved(options const& opts) -> bool
{
  const auto missing = unresolved_sources<Module>(opts);
  for(auto const& source : missing)
  {
    std::println(stderr, "cannot resolve {}: {}", source.path, source.reason);
  }
  if(exposes_namespace<Module> and opts.namespace_header.empty())
  {
    std::println(stderr, "a published namespace needs a generated header, pass -N <file>");
    return true;
  }
  return not missing.empty();
}

/** @brief names on stderr each enumeration of an exposed namespace that Qt or QML will not find */
template <typename Module> void report_unseen_enums()
{
  template for(constexpr auto ns : exposed_namespaces<Module>)
  {
    template for(constexpr auto line : std::define_static_array(qt::detail::unseen_enums_of(ns)))
    {
      std::println(stderr, "{}", line);
    }
  }
}

/** @brief what comes before the document; false after a message on stderr
 *
 * Writes the namespace header @p opts asks for.
 */
template <typename Module> auto prepare(options const& opts) -> bool
{
  if(report_unresolved<Module>(opts))
  {
    return false;
  }
  report_unseen_enums<Module>();
  return opts.namespace_header.empty()
      or write_text(opts.namespace_header, format_namespaces<Module>(opts));
}
} // namespace detail

/** @brief the metatypes document of @p Module, as JSON text */
template <typename Module> auto format_metatypes(options const& opts = {}) -> std::string
{
  std::string             out;
  serde::json::serializer ser{out};
  ser.dump(metatypes_of<Module>(opts));
  return out;
}

/** @brief writes @p Module's metatypes document to @p output
 *
 * The whole exporter, so a build declares a program whose `main` is one line:
 *
 * ```cpp
 * int main(int, char** argv) { return reflex::qt::moc::write_metatypes<app_types>(argv[1]); }
 * ```
 *
 * Nothing is opened until every exposed header resolves, so a failure leaves no
 * truncated document behind. Every failure names what failed on stderr. An
 * enumeration of an exposed namespace that Qt or QML will not find is named there
 * too, and is no failure.
 *
 * @return `EXIT_SUCCESS`, or `EXIT_FAILURE` when a header did not resolve or
 *         @p output could not be written.
 */
template <typename Module>
auto write_metatypes(std::filesystem::path const& output, options const& opts = {}) -> int
{
  if(not detail::prepare<Module>(opts))
  {
    return EXIT_FAILURE;
  }
  const bool written = detail::write_text(output, format_metatypes<Module>(opts) + '\n');
  return written ? EXIT_SUCCESS : EXIT_FAILURE;
}

/** @brief the exporter program, driven by the command line the build passes it
 *
 * `reflex_build.qt.add_metatypes` runs the exporter as
 * `<program> <output> -I <root> ...`, so an exporter's `main` is one line:
 *
 * ```cpp
 * int main(int argc, char** argv)
 * {
 *   return reflex::qt::moc::export_main<app_types>(argc, argv);
 * }
 * ```
 *
 * ```
 * usage: <program> <output|-> [-I <include-root>]... [-C <compile-dir>] [-N <namespace-header>]
 * ```
 *
 * The one positional is the output path, or `-` for stdout. `-I` roots become
 * @ref options::include_roots, `-C` becomes @ref options::compile_dir and `-N`
 * @ref options::namespace_header. Each takes `-I<path>` and `-I <path>`. A
 * missing path, a second positional, a second `-C` or `-N` and any other
 * `-`-leading argument are each an error naming themselves, never an output
 * path.
 *
 * @return `EXIT_SUCCESS`, or `EXIT_FAILURE` after a message on stderr.
 */
template <typename Module> auto export_main(int argc, char** argv) -> int
{
  const std::string_view program = argc > 0 ? argv[0] : "exporter";
  const auto             usage   = [program]
  {
    std::println(stderr, "usage: {} <output|-> [-I <include-root>]... [-C <compile-dir>] "
                         "[-N <namespace-header>]", program);
    return EXIT_FAILURE;
  };

  options     opts;
  std::string output;

  for(int i = 1; i < argc; ++i)
  {
    const std::string_view arg{argv[i]};
    std::string_view       value;

    if(arg == "-I" or arg == "-C" or arg == "-N")
    {
      if(i + 1 == argc)
      {
        std::println(stderr, "{}: {} needs a {}", program, arg, arg == "-N" ? "file" : "directory");
        return usage();
      }
      value = argv[++i];
    }
    else if(arg.starts_with("-I") or arg.starts_with("-C") or arg.starts_with("-N"))
    {
      value = arg.substr(2);
    }
    else if(arg.size() > 1 and arg.starts_with('-'))
    {
      std::println(stderr, "{}: unknown option {}", program, arg);
      return usage();
    }
    else
    {
      if(not output.empty())
      {
        std::println(stderr, "{}: more than one output path: {} then {}", program, output, arg);
        return usage();
      }
      output = arg;
      continue;
    }

    if(value.empty())
    {
      std::println(stderr, "{}: {} needs a {}", program, arg.substr(0, 2),
                   arg.starts_with("-N") ? "file" : "directory");
      return usage();
    }
    if(arg.starts_with("-I"))
    {
      opts.include_roots.emplace_back(value);
    }
    else if(arg.starts_with("-N"))
    {
      if(not opts.namespace_header.empty())
      {
        std::println(stderr, "{}: more than one -N file: {} then {}", program,
                     opts.namespace_header.string(), value);
        return usage();
      }
      opts.namespace_header = value;
    }
    else if(not opts.compile_dir.empty())
    {
      std::println(
          stderr, "{}: more than one -C directory: {} then {}", program,
          opts.compile_dir.string(), value);
      return usage();
    }
    else
    {
      opts.compile_dir = value;
    }
  }

  if(output.empty())
  {
    std::println(stderr, "{}: no output path", program);
    return usage();
  }
  if(output != "-")
  {
    return write_metatypes<Module>(output, opts);
  }
  if(not detail::prepare<Module>(opts))
  {
    return EXIT_FAILURE;
  }
  std::cout << format_metatypes<Module>(opts) << '\n';
  std::cout.flush();
  return std::cout ? EXIT_SUCCESS : EXIT_FAILURE;
}
} // namespace reflex::qt::moc
