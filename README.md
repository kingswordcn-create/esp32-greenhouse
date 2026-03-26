# Arduino ESP32 Project

This project is designed to demonstrate the capabilities of the Arduino platform using the ESP32 microcontroller. It includes functionalities for connecting to Wi-Fi and utilizing a custom library for specific tasks.

## Project Structure

- **src/**: Contains the main source files.
  - **main.cpp**: The entry point of the project, responsible for initializing the Wi-Fi connection and the main program logic.
  - **wifi.cpp**: Implements the functionality for connecting to a specified Wi-Fi network.
  - **wifi.h**: Header file for `wifi.cpp`, declaring functions and variables related to Wi-Fi connection.

- **lib/**: Contains custom libraries.
  - **custom_lib/**: A directory for custom library files.
    - **custom_lib.cpp**: Implements the functionality of the custom library.
    - **custom_lib.h**: Header file for `custom_lib.cpp`, declaring functions and classes in the custom library.

- **include/**: Contains configuration files.
  - **config.h**: Includes project configuration options, such as Wi-Fi SSID and password.

- **platformio.ini**: Configuration file for PlatformIO, defining the project environment, library dependencies, and build options.

- **package.json**: Configuration file for npm, listing project dependencies and scripts.

- **.vscode/**: Contains Visual Studio Code settings and configurations.
  - **settings.json**: VS Code settings for code formatting and extension configurations.
  - **launch.json**: Debug configuration file, defining how to start and debug the project.
  - **tasks.json**: Defines VS Code tasks for building and uploading code.

## Usage

1. Clone the repository to your local machine.
2. Open the project in Visual Studio Code.
3. Install the necessary extensions for Arduino and PlatformIO.
4. Configure the `config.h` file with your Wi-Fi credentials.
5. Build and upload the project to your ESP32 device using PlatformIO.

## License

This project is licensed under the MIT License. See the LICENSE file for more information.