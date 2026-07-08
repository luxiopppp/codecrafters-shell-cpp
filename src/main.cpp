#include <iostream>
#include <ostream>
#include <string>

void error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
}

std::string type_command(std::string args) {
  if (args == "exit" || args == "echo" || args == "type") {
    return "builtin";
  }
  
  return "";
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  while (true) {
    std::cout << "$ ";

    std::string command;
    std::getline(std::cin, command);

    if (command == "exit") {
      break;
    }
    else if (command.substr(0, 5) == "echo ") {
      std::cout << command.substr(5) << std::endl;
    }
    else if (command.substr(0, 5) == "type ") {
      std::string type = type_command(command.substr(5));
      if (type == "builtin") {
        std::cout << command.substr(5) << " is a shell builtin" << std::endl;
      }
      else {
        std::cout << command.substr(5) << ": not found" << std::endl;
      }
    }
    else { 
      error_message(command);
    }
  }

}
