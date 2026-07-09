#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

std::vector<std::string> valid_commands = {"exit", "echo", "type"};

void error_message(std::string input) {
  std::cout << input << ": command not found" << std::endl;
}

void type_command(std::string input) {
  input.erase(0,5);
  auto args = std::find(std::begin(valid_commands), std::end(valid_commands), input);
  
  if (args != std::end(valid_commands)) {
    std::cout << input << " is a shell builtin" << std::endl;
  } else {
    std::string pathvar = std::getenv("PATH");
    std::istringstream path_stream(pathvar);
    std::string pathsplit;
    while (std::getline(path_stream, pathsplit, ':')) {
      std::string filepath = pathsplit + '/' + input;
      if (std::filesystem::exists(filepath) && (
            (std::filesystem::status(filepath).permissions() & std::filesystem::perms::owner_exec) != std::filesystem::perms::none || 
            (std::filesystem::status(filepath).permissions() & std::filesystem::perms::group_exec) != std::filesystem::perms::none || 
            (std::filesystem::status(filepath).permissions() & std::filesystem::perms::others_exec) != std::filesystem::perms::none)) {
          std::cout << input << " is " << filepath << std::endl;
          return;
      }
    }   
    std::cout << input << ": not found" << std::endl;
  }
}

void echo_command(std::string input) {
  input.erase(0,5);
  std::cout << input << std::endl;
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
      error_message(input);
    }
  }

}
