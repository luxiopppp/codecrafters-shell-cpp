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

std::vector<std::string> valid_commands = {"exit", "echo", "type"};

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

int execute_command(std::string &command) {
  const auto parsed_command = tokenize(command);
  if () {
  }
  else {
    error_message(parsed_command[0]);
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
