#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <iterator>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>

void type_command(const std::vector<std::string>& args);
void echo_command(const std::vector<std::string>& args);
void print_working_directory(const std::vector<std::string>&);
void execute_command(const std::vector<std::string>& args);

using CommandHandler = std::function<void(const std::vector<std::string>&)>;
extern std::unordered_map<std::string, CommandHandler> builtins;

std::unordered_map<std::string, CommandHandler> builtins = {
  {"echo", [](const std::vector<std::string> &args) {
    for (size_t i = 1; i < args.size(); ++i) {
      std::cout << args[i];
      if (i+1 < args.size()) std::cout << " ";
    }
    std::cout << std::endl;
  }},
  {"type", type_command},
  {"pwd", print_working_directory},
};

void run_external(const std::vector<std::string> &tokens) {
  std::vector<char*> argv;
  for (const auto &token : tokens) {
    argv.push_back(const_cast<char*>(token.c_str()));
  }
  argv.push_back(nullptr);

  pid_t pid = fork();

  if (pid == 0) {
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
  std::istringstream stream(input);
  std::string token;
  while (stream >> token) {
    tokens.push_back(token);
  }
  return tokens;
}

void error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
}

void type_command(const std::vector<std::string> &args) {
  if (args.size() < 2) {
    std::cout << "type: missing argument" << std::endl;
    return;
  }

  const std::string command = args[1];
  auto it = builtins.find(command);
  
  if (it != builtins.end()) {
    std::cout << command << " is a shell builtin" << std::endl;
    return;
  } 

  auto path = find_executable(command);
  if (path.has_value()) {
    std::cout << command << " is " << path.value() << std::endl;
  }
  else {
    std::cout << command << ": not found" << std::endl;
  }
}

void echo_command(std::string command) {
  command.erase(0,5);
  std::cout << command << std::endl;
}

void print_working_directory(const std::vector<std::string>&) {
  std::cout << std::filesystem::current_path().string() << std::endl;
}

void execute_command(const std::vector<std::string> &args) {
  if (args.empty()) return;

  const std::string &keyword = args[0];
  
  auto it = builtins.find(keyword);
  if (it != builtins.end()) {
    it->second(args);
    return;
  } 

  auto path = find_executable(keyword);
  if (path.has_value()) {
    run_external(args);
  } else {
    error_message(keyword);
  }
}

void repl() {
  while (true) {
    std::cout << "$ ";
    std::string input;
    std::getline(std::cin, input);

    if (input == "exit") break;
    
    auto tokens = tokenize(input);
    execute_command(tokens);
  }
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;
  repl();
  return 0;
}
