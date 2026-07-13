#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>
#include <sys/wait.h>

std::vector<std::string> valid_commands = {"exit", "echo", "type"};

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

void type_command(std::string command) {
  command.erase(0,5);
  auto it = std::find(std::begin(valid_commands), std::end(valid_commands), command);
  
  if (it != std::end(valid_commands)) {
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


int execute_command(std::string &command) {
  auto tokens = tokenize(command);
  if (tokens.empty()) return 0;

  const std::string &keyword = tokens[0];
  auto path = find_executable(keyword);

  if (path.has_value()) {
    run_external(tokens);
    return 0;
  } else {
    error_message(keyword);
    return 1;
  }
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  while (true) {
    std::cout << "$ ";

    std::string input;
    std::getline(std::cin, input);

    if (input == "exit") {
      break;
    }
    else if (input.substr(0, 5) == "echo ") {
      echo_command(input);
    }
    else if (input.substr(0, 5) == "type ") {
      type_command(input);    
    }
    else { 
      execute_command(input);
    }
  }

}
