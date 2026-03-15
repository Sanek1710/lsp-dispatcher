cmake_minimum_required(VERSION 3.10.0)
project(lsp-dispatcher VERSION 0.1.0 LANGUAGES C CXX)

add_subdirectory(jsonrpc)

add_executable(lsp-dispatcher main.cpp jsonrpc-dispatcher.cpp document-storage.cpp)
target_link_libraries(lsp-dispatcher json-rpc)


add_executable(error error.cpp)