#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <functional>
#include <iostream>
#include <optional>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>
#include <readline/readline.h>
#include <readline/history.h>

struct Redirection {
  std::string file;
  bool append = false;
};

bool type_command(const std::vector<std::string>& args);
bool echo_command(const std::vector<std::string>& args);
bool exit_command(const std::vector<std::string>&);
bool pwd_command(const std::vector<std::string>&);
bool cd_command(const std::vector<std::string>& args);
bool execute_command(const std::vector<std::string>& args);
bool complete_command(const std::vector<std::string>& args);

bool redirect(const Redirection &redirection, int target_fd);
char* command_generator(const char* text, int state);
char** command_completion(const char* text, int start, int end);
std::set<std::string> find_matching_files(const char* prefix);
std::set<std::string> find_matching_executables(const char* prefix);
bool completing_first_word = true;

using CommandHandler = std::function<bool(const std::vector<std::string>&)>;
extern std::unordered_map<std::string, CommandHandler> builtins;

std::unordered_map<std::string, CommandHandler> builtins = {
  {"exit", exit_command},
  {"echo", echo_command},
  {"type", type_command},
  {"pwd", pwd_command},
  {"cd", cd_command},
  {"complete", complete_command},
};

std::unordered_map<std::string, std::string> completions;

char** command_completion(const char* text, int start, int end) {
  completing_first_word = (start == 0);

  char** matches = rl_completion_matches(text, command_generator);

  if (matches != nullptr && matches[0] != nullptr && matches[1] == nullptr) {
    std::string m = matches[0];
    if (!m.empty() && m.back() == '/') {
      rl_completion_append_character = '\0';
    } else {
      rl_completion_append_character = ' ';
    }
  }

  return matches;
}

char* command_generator(const char* text, int state) {
  static std::vector<std::string> matches;
  static size_t match_index;

  if(!state) {
    matches.clear();
    match_index = 0;
    
    if (completing_first_word) {
      for (const auto& [nombre, handler] : builtins) {
        if (nombre.starts_with(text)) {
          matches.push_back(nombre);
        }
      }
      
      auto executables = find_matching_executables(text);
      for (const auto &exe : executables) {
          matches.push_back(exe);
      }
    } else {
      auto files = find_matching_files(text);
      for (const auto &file : files) {
          matches.push_back(file);
      }
    }
  }

  if (match_index < matches.size()) {
    char* match = strdup(matches[match_index].c_str());
  
    match_index++;
    return match;
  }

  return nullptr;
}

bool redirect(const Redirection &redirection, int target_fd) {
  int write_flag = O_TRUNC;
  if (redirection.append) write_flag = O_APPEND;
  int fd = open(redirection.file.c_str(), O_WRONLY | O_CREAT | write_flag , 0664);
  if (fd == -1) {
    return false;
  }
  dup2(fd, target_fd);
  close(fd);
  return true;
}

void run_external(const std::vector<std::string> &tokens, const Redirection &stdout, const Redirection &stderr) {
  std::vector<char*> argv;
  for (const auto &token : tokens) {
    argv.push_back(const_cast<char*>(token.c_str()));
  }
  argv.push_back(nullptr);

  pid_t pid = fork();

  if (pid == 0) {
    if (!stdout.file.empty()) {
      if (!redirect(stdout, STDOUT_FILENO)) {
        std::cerr << "cannot open " << stdout.file << std::endl;
        std::exit(1);
      }
    }
    if (!stderr.file.empty()) {
      if (!redirect(stderr, STDERR_FILENO)) {
        std::cerr << "cannot open " << stderr.file << std::endl;
        std::exit(1);
      }
    }
    execvp(argv[0], argv.data());

    std::cerr << "execvp failed" << std::endl;
    std::exit(1);
  } else if (pid > 0) {
    int status;
    waitpid(pid, &status, 0);
  } else {
    std::cerr << "fork failed" << std::endl;
  }
}

std::set<std::string> find_matching_files(const char* prefix) {
  std::set<std::string> matches;

  std::filesystem::path p = std::filesystem::path(prefix);
  std::string p_dir = p.parent_path().string();
  std::string p_file = p.filename().string();

  std::string dir;
  std::string display_prefix;

  std::string match;

  if (p_dir == "") {
    dir = std::filesystem::current_path().string();
    display_prefix = "";
  } else {
    dir = p_dir;
    display_prefix = p_dir + "/";
  }

  if (std::filesystem::exists(dir) && std::filesystem::is_directory(dir)) {
    for (const auto &entry : std::filesystem::directory_iterator(dir)) {
      if (entry.path().filename().string().starts_with(p_file)) {
        if (std::filesystem::is_directory(entry.path())) {
          match = display_prefix + entry.path().filename().string() + "/";
        } else {
          match = display_prefix + entry.path().filename().string();
        }
        matches.insert(match);
      }
    }
  }

  return matches;
}

std::set<std::string> find_matching_executables(const char* prefix) {
  std::set<std::string> matches;

  const char* path_env = std::getenv("PATH");
  if (path_env == nullptr) return matches;


  std::istringstream path_stream(path_env);
  std::string dir;

  while (std::getline(path_stream, dir, ':')) {
    if (std::filesystem::exists(dir) && std::filesystem::is_directory(dir)) {
      for (const auto &entry : std::filesystem::directory_iterator(dir)) {
        if (entry.path().filename().string().starts_with(prefix)) {
          auto perms = std::filesystem::status(entry.path()).permissions();
          bool executable =
              (perms & std::filesystem::perms::owner_exec) != std::filesystem::perms::none ||
              (perms & std::filesystem::perms::group_exec) != std::filesystem::perms::none ||
              (perms & std::filesystem::perms::others_exec) != std::filesystem::perms::none;
          if (executable) matches.insert(entry.path().filename().string());
        }
      }
    }
  }

  return matches;
}

std::optional<std::string> find_executable(const std::string &command) {
  const char* path_env = std::getenv("PATH");
  if (path_env == nullptr) return std::nullopt;
  
  std::istringstream path_stream(path_env);
  std::string dir;
  while (std::getline(path_stream, dir, ':')) {
    std::string filepath = dir + '/' + command;
    if (std::filesystem::exists(filepath)) {
      auto perms = std::filesystem::status(filepath).permissions();
      bool executable =
          (perms & std::filesystem::perms::owner_exec) != std::filesystem::perms::none ||
          (perms & std::filesystem::perms::group_exec) != std::filesystem::perms::none ||
          (perms & std::filesystem::perms::others_exec) != std::filesystem::perms::none;
      if (executable) return filepath;
    }
  }
  return std::nullopt;
}

std::vector<std::string> tokenize(const std::string &input) {
  std::vector<std::string> tokens;
  std::string current_token;
  bool inside_squotes = false;
  bool inside_dquotes = false;

  for (size_t i = 0; i < input.size(); i++) {
    char c = input[i];

    if (c == '\"' && !inside_squotes) {
      inside_dquotes = !inside_dquotes;
      continue;
    }

    if (c == '\'' && !inside_dquotes) {
      inside_squotes = !inside_squotes;
      continue;
    }

    if (c == '\\' && !inside_dquotes && !inside_squotes) {
      if (i+1 < input.size()) {
        current_token += input[i+1];
        i++;
      }
      continue;
    }
  
    if (c == ' ' && !inside_dquotes && !inside_squotes) {
      if (!current_token.empty()) {
        tokens.push_back(current_token);
        current_token.clear();
      }
      continue;
    }
    
    if (c == '\\' && inside_dquotes) {
      if (i+1 < input.size() && (input[i+1] == '\"' || input[i+1] == '\\')) {
        current_token += input[i+1];
        i++;
      } else {
        current_token += c;
      }
      continue;
    }

    current_token += c;
  }

  if (!current_token.empty()) {
    tokens.push_back(current_token);
  }

  return tokens;
}

bool exit_command(const std::vector<std::string> &) {
  return false;
}

bool error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
  return true;
}

bool type_command(const std::vector<std::string> &args) {
  if (args.size() < 2) {
    std::cout << "type: missing argument" << std::endl;
    return true;
  }

  const std::string command = args[1];
  auto it = builtins.find(command);
  
  if (it != builtins.end()) {
    std::cout << command << " is a shell builtin" << std::endl;
    return true;
  } 

  auto path = find_executable(command);
  if (path.has_value()) {
    std::cout << command << " is " << path.value() << std::endl;
  }
  else {
    std::cout << command << ": not found" << std::endl;
  }

  return true;
}

bool complete_command(const std::vector<std::string>& args) {
  if (args.size() < 2) {
    std::cout << "complete: missing argument" << std::endl;
    return true;
  }

  const std::string flag = args[1];
  
  if (flag == "-p") {
    auto c = completions.find(args[2]);
    
    if (c == completions.end()) {
      std::cout << "complete: " << args[2] << ": no completion specification" << std::endl;
      return true;
    }

    std::cout << "complete -C '" << c->second << "' "<< c->first << std::endl;
  } else if (flag == "-C") {
    if (args.size() >= 4) {
      completions.insert({ std::string(args[3]), args[2] });
    }
  }

  return true;
}

bool echo_command(const std::vector<std::string>& args) {
  for (size_t i = 1; i < args.size(); i++) {
    std::cout << args[i];
    if (i+1 < args.size()) std::cout << ' ';
  }
  std::cout << std::endl;
  return true;
}

bool pwd_command(const std::vector<std::string>&) {
  std::cout << std::filesystem::current_path().string() << std::endl;
  return true;
}

bool execute_command(const std::vector<std::string> &args) {
  if (args.empty()) return true;

  Redirection stdout;
  Redirection stderr;
  std::vector<std::string> command_args;

  for (size_t i = 0; i < args.size(); ++i) {
    std::string a = args[i];
    if (a == ">" || a == "1>") {
      if (i+1 < args.size()) {
        stdout.file = args[i+1];
      }
      break;
    } else if (a == "2>") {
      if (i+1 < args.size()) {
        stderr.file = args[i+1];
      }
      break;
    } else if (a == ">>" || a == "1>>") {
      if (i+1 < args.size()) {
        stdout.file = args[i+1];
        stdout.append = true;
      }
      break;
    } else if (a == "2>>") {
      if (i+1 < args.size()) {
        stderr.file = args[i+1];
        stderr.append = true;
      }
      break;
    }

    command_args.push_back(a);
  }

  if (command_args.empty()) return true;

  const std::string &keyword = command_args[0];
  
  auto it = builtins.find(keyword);
  if (it != builtins.end()) {
    int oldfd_stdout = -1;
    int oldfd_stderr = -1;
    
    if (!stdout.file.empty()) {
      oldfd_stdout = dup(STDOUT_FILENO);
      if (!redirect(stdout, STDOUT_FILENO)) {
        std::cerr << "cannot open " << stdout.file << std::endl;
        return true;
      }
    }

    if (!stderr.file.empty()) {
      oldfd_stderr = dup(STDERR_FILENO);
      if (!redirect(stderr, STDERR_FILENO)) {
        std::cerr << "cannot open " << stderr.file << std::endl;
        return true;
      }
    }

    bool res = it->second(command_args);

    if (oldfd_stdout != -1) {
      dup2(oldfd_stdout, STDOUT_FILENO);
      close(oldfd_stdout);
    }

    if (oldfd_stderr != -1) {
      dup2(oldfd_stderr, STDERR_FILENO);
      close(oldfd_stderr);
    }

    return res;
  } 

  auto path = find_executable(keyword);
  if (path.has_value()) {
    run_external(command_args, stdout, stderr);
  } else {
    error_message(keyword);
  }

  return true;
}

bool cd_command(const std::vector<std::string>& args) {
  if (args.size() < 2) {
    std::cout << "cd: missing argument" << std::endl;
    return true;
  }
  
  const char* home_path = std::getenv("HOME");

  if (args[1] == "~") {
    std::filesystem::current_path(home_path);
  } else if (std::filesystem::is_directory(args[1])) {
    std::filesystem::current_path(args[1]);
  } else {
    std::cout << "cd: " << args[1] << ": No such file or directory" << std::endl;
  }

  return true;
}

void repl() {
  while (true) {
    std::string input(readline("$ "));
    
    auto tokens = tokenize(input);
    if(!execute_command(tokens)) break;
  }
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
  rl_attempted_completion_function = command_completion;
  repl();
  return 0;
}
