#include <iostream>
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

    if (command == "exit") {
      break;
    }
        
    error_message(command);
  }

}
