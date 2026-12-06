#include "http_handler.h"
#include "http_request.h"
#include "http_response.h"

#include <cassert>
#include <iostream>
#include <string>
#include <string_view>
#include <fstream>
#include <filesystem>
#include <cstdlib>

using namespace std;
namespace fs = std::filesystem;

http_handler handler;
http_response resp;

// 创建测试文件
void createFile(const string &path, const string &content){
    ofstream file(path, ios::binary);
    assert(file.is_open());

    file.write(content.data(), content.size());
    assert(file.good());
}

// 初始化测试资源
void initFiles(){
    fs::create_directories("www/images");
    fs::create_directories("www/dir");

    createFile("www/index.html", "<h1>Hello</h1>");
    createFile("www/hello.txt", "Hello World");
    createFile("www/style.css", "body{color:red;}");
    createFile("www/empty.txt", "");
    createFile("www/unknown.xyz", "Unknown");
    createFile("www/TEST.TXT", "UpperCase");

    // 二进制文件，包含空字符
    string binary(5000, '\0');

    for(size_t i = 0; i < binary.size(); i++){
        binary[i] = static_cast<char>(i % 256);
    }

    createFile("www/images/test.png", binary);
}

// 构造并处理 HTTP 请求
string request(const string &method, const string &path){
    http_request req;

    string buffer =
        method + " " + path + " HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "\r\n";

    string_view mess(buffer);

    req.parse(mess);

    assert(req.isComplete());
    assert(!req.isFailed());

    return handler.handlerRequest(req, resp);
}

// 获取响应状态码
int getStatus(const string &response){
    auto pos = response.find(' ');
    assert(pos != string::npos);

    return stoi(response.substr(pos + 1, 3));
}

// 获取指定 Header
string getHeader(const string &response, const string &key){
    auto pos = response.find("\r\n" + key + ":");

    assert(pos != string::npos);

    pos += key.size() + 3;

    auto end = response.find("\r\n", pos);
    assert(end != string::npos);

    string value = response.substr(pos, end - pos);

    auto first = value.find_first_not_of(" \t");

    if(first == string::npos)
        return "";

    return value.substr(first);
}

// 获取响应 Body
string getBody(const string &response){
    auto pos = response.find("\r\n\r\n");

    assert(pos != string::npos);

    return response.substr(pos + 4);
}

// 检查响应长度以及连接状态
void checkResponse(const string &response){
    string body = getBody(response);

    assert(
        getHeader(response, "content-length")
        == to_string(body.size())
    );

    assert(getHeader(response, "connection") == "close");
}

// 1. HTML 文件
void testHtml(){
    string result = request("GET", "/index.html");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "text/html");
    assert(getBody(result) == "<h1>Hello</h1>");

    checkResponse(result);

    cout << "testHtml PASS\n";
}

// 2. TXT 文件
void testTxt(){
    string result = request("GET", "/hello.txt");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "text/plain");
    assert(getBody(result) == "Hello World");

    checkResponse(result);

    cout << "testTxt PASS\n";
}

// 3. CSS 文件
void testCss(){
    string result = request("GET", "/style.css");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "text/css");
    assert(getBody(result) == "body{color:red;}");

    checkResponse(result);

    cout << "testCss PASS\n";
}

// 4. 首页路径
void testRoot(){
    string result = request("GET", "/");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "text/html");
    assert(getBody(result) == "<h1>Hello</h1>");

    checkResponse(result);

    cout << "testRoot PASS\n";
}

// 5. 二进制文件
void testBinary(){
    string result = request("GET", "/images/test.png");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "image/png");

    string body = getBody(result);

    assert(body.size() == 5000);

    for(size_t i = 0; i < body.size(); i++){
        assert(static_cast<unsigned char>(body[i]) == i % 256);
    }

    checkResponse(result);

    cout << "testBinary PASS\n";
}

// 6. 空文件
void testEmptyFile(){
    string result = request("GET", "/empty.txt");

    assert(getStatus(result) == 200);
    assert(getBody(result).empty());
    assert(getHeader(result, "content-length") == "0");

    checkResponse(result);

    cout << "testEmptyFile PASS\n";
}

// 7. 文件不存在
void testNotFound(){
    string result = request("GET", "/notexist.html");

    assert(getStatus(result) == 404);
    assert(getBody(result) == "Not Found");
    assert(getHeader(result, "content-type") == "text/plain");

    checkResponse(result);

    cout << "testNotFound PASS\n";
}

// 8. 非法路径
void testIllegalPath(){
    string result = request("GET", "/../secret.txt");

    assert(getStatus(result) == 403);
    assert(getBody(result) == "Forbidden");

    checkResponse(result);

    cout << "testIllegalPath PASS\n";
}

// 9. 暂不支持的 URL 编码
void testEncodedPath(){
    string result = request("GET", "/hello%20world.txt");

    assert(getStatus(result) == 403);

    checkResponse(result);

    cout << "testEncodedPath PASS\n";
}

// 10. 请求目录而不是普通文件
void testDirectory(){
    string result = request("GET", "/dir");

    assert(getStatus(result) == 403);
    assert(getBody(result) == "Forbidden");

    checkResponse(result);

    cout << "testDirectory PASS\n";
}

// 11. 不支持的请求方法
void testUnsupportedMethod(){
    string result = request("POST", "/index.html");

    assert(getStatus(result) == 501);
    assert(getBody(result) == "Not Implemented");

    checkResponse(result);

    cout << "testUnsupportedMethod PASS\n";
}

// 12. 未知文件扩展名
void testUnknownType(){
    string result = request("GET", "/unknown.xyz");

    assert(getStatus(result) == 200);

    assert(
        getHeader(result, "content-type")
        == "application/octet-stream"
    );

    assert(getBody(result) == "Unknown");

    checkResponse(result);

    cout << "testUnknownType PASS\n";
}

// 13. 大写文件扩展名
void testUppercaseExtension(){
    string result = request("GET", "/TEST.TXT");

    assert(getStatus(result) == 200);
    assert(getHeader(result, "content-type") == "text/plain");
    assert(getBody(result) == "UpperCase");

    checkResponse(result);

    cout << "testUppercaseExtension PASS\n";
}

// 14. 带查询参数的请求
void testQuery(){
    string result = request("GET", "/index.html?id=123");

    assert(getStatus(result) == 200);
    assert(getBody(result) == "<h1>Hello</h1>");

    checkResponse(result);

    cout << "testQuery PASS\n";
}

// 15. 连续请求，验证 reset()
void testMultipleRequests(){
    string result = request("GET", "/notexist.txt");

    assert(getStatus(result) == 404);
    checkResponse(result);

    result = request("GET", "/hello.txt");

    assert(getStatus(result) == 200);
    assert(getBody(result) == "Hello World");

    checkResponse(result);

    // 确认 Content-Length 没有重复
    auto first = result.find("\r\ncontent-length:");

    assert(first != string::npos);

    assert(
        result.find("\r\ncontent-length:", first + 1)
        == string::npos
    );

    result = request("GET", "/empty.txt");

    assert(getStatus(result) == 200);
    assert(getBody(result).empty());

    checkResponse(result);

    cout << "testMultipleRequests PASS\n";
}

int main(){
    // 创建独立测试目录，避免覆盖项目资源
    fs::path oldPath = fs::current_path();

    char tempPath[] = "/tmp/http_handler_test_XXXXXX";

    char *dir = mkdtemp(tempPath);
    assert(dir != nullptr);

    fs::path testPath(dir);

    fs::current_path(testPath);

    initFiles();

    testHtml();
    testTxt();
    testCss();
    testRoot();
    testBinary();
    testEmptyFile();
    testNotFound();
    testIllegalPath();
    testEncodedPath();
    testDirectory();
    testUnsupportedMethod();
    testUnknownType();
    testUppercaseExtension();
    testQuery();
    testMultipleRequests();

    // 恢复工作目录，清理测试资源
    fs::current_path(oldPath);
    fs::remove_all(testPath);

    cout << "\nAll 15 tests passed!\n";

    return 0;
}