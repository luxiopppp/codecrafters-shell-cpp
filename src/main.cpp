#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fcntl.h>
#include <functional>
#include <iostream>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>

bool type_command(const std::vector<std::string>& args);
bool echo_command(const std::vector<std::string>& args);
bool exit_command(const std::vector<std::string>&);
bool pwd_command(const std::vector<std::string>&);
bool cd_command(const std::vector<std::string>& args);
bool execute_command(const std::vector<std::string>& args);

using CommandHandler = std::function<bool(const std::vector<std::string>&)>;
extern std::unordered_map<std::string, CommandHandler> builtins;

std::unordered_map<std::string, CommandHandler> builtins = {
  {"exit", exit_command},
  {"echo", echo_command},
  {"type", type_command},
  {"pwd", pwd_command},
  {"cd", cd_command},
};

void run_external(const std::vector<std::string> &tokens, std::string output_file) {
  std::vector<char*> argv;
  for (const auto &token : tokens) {
    argv.push_back(const_cast<char*>(token.c_str()));
  }
  argv.push_back(nullptr);

  pid_t pid = fork();

  if (pid == 0) {
    if (!output_file.empty()) {
      int fd = open(output_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (fd != -1) {
        dup2(fd, STDOUT_FILENO);
        close(fd);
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

bool error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
  return true;
}

bool exit_command(const std::vector<std::string> &) {
  return false;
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

  std::string output_file;
  std::vector<std::string> command_args;

  for (size_t i = 0; i < args.size(); ++i) {
    std::string a = args[i];
    if (a == ">" || a == "1>") {
      if (i+1 < args.size()) {
        output_file = args[i+1];
      }
      break;
    }
    command_args.push_back(a);
  }

  if (command_args.empty()) return true;

  const std::string &keyword = command_args[0];
  
  auto it = builtins.find(keyword);
  if (it != builtins.end()) {
    if (!output_file.empty()) {
      int oldfd = dup(STDOUT_FILENO);
      int fd = open(output_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0664);
      if (fd == -1) {
        std::cerr << "cannot open " << output_file << std::endl;
        return true;
      }
      dup2(fd, STDOUT_FILENO);
      close(fd);

      bool res = it->second(command_args);

      dup2(oldfd, STDOUT_FILENO);
      close(oldfd);
      return res;
    }
    return it->second(command_args);
  } 

  auto path = find_executable(keyword);
  if (path.has_value()) {
    run_external(command_args, output_file);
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
    std::cout << "$ ";
    std::string input;
    std::getline(std::cin, input);
    
    auto tokens = tokenize(input);
    if(!execute_command(tokens)) break;
  }
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
  repl();
  return 0;
}
