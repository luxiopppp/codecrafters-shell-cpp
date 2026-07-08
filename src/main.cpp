#include <cstdio>
#include <iostream>
#include <ostream>
#include <string>

void error_message(std::string command) {
  std::cout << command << ": command not found" << std::endl;
}

int main() {
  // Flush after every std::cout / std:cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  while (true) {
    std::cout << "$ ";

    std::string command;
    std::cin >> command;

    std::cout << "COMANDO: " << command << std::endl;

    if (command == "exit") {
      break;
    }
    else if (command.substr(0, 5) == "echo ") {
      std::cout << command.substr(5) << std::endl;
    }
    else { 
      error_message(command);
    }
  }

}
