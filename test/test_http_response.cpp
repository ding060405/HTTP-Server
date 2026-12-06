#include "http_response.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

// 辅助函数：提取指定 header 的所有值
vector<string> getHeaderValues(const string &response,
                               const string &key){
    vector<string> values;

    size_t pos = response.find("\r\n");
    assert(pos != string::npos);
    pos += 2;

    while(true){
        size_t end = response.find("\r\n", pos);
        assert(end != string::npos);

        // 遇到空行，header 结束
        if(end == pos)
            break;

        string line = response.substr(pos, end - pos);
        size_t colon = line.find(':');

        assert(colon != string::npos);

        if(line.substr(0, colon) == key){
            size_t first = line.find_first_not_of(
                " \t", colon + 1
            );

            if(first == string::npos)
                values.push_back("");
            else
                values.push_back(line.substr(first));
        }

        pos = end + 2;
    }

    return values;
}

// 辅助函数：提取 body
string getResponseBody(const string &response){
    size_t pos = response.find("\r\n\r\n");

    assert(pos != string::npos);

    return response.substr(pos + 4);
}

// 1. 默认响应
void testDefault(){
    http_response resp;

    string result = resp.serialize();

    assert(result == "HTTP/1.1 200 OK\r\n\r\n");
    assert(resp.getLength() == 0);

    cout << "testDefault PASS\n";
}

// 2. 状态码和状态描述
void testState(){
    http_response resp;

    resp.setState(404, "Not Found");

    string result = resp.serialize();

    assert(result.find("HTTP/1.1 404 Not Found\r\n") == 0);

    resp.setState(500, "Internal Server Error");

    result = resp.serialize();

    assert(result.find(
        "HTTP/1.1 500 Internal Server Error\r\n") == 0);

    cout << "testState PASS\n";
}

// 3. HTTP 版本
void testVersion(){
    http_response resp;

    resp.setVersion("HTTP/1.0");

    string result = resp.serialize();

    assert(result.find("HTTP/1.0 200 OK\r\n") == 0);

    cout << "testVersion PASS\n";
}

// 4. Header 覆盖
void testSetHeader(){
    http_response resp;

    resp.setHeader("Content-Type", {"text/html"});
    resp.setHeader("Content-Type", {"application/json"});

    string result = resp.serialize();

    auto values = getHeaderValues(result, "content-type");

    assert(values.size() == 1);
    assert(values[0] == "application/json");

    cout << "testSetHeader PASS\n";
}

// 5. Header 追加
void testAddHeader(){
    http_response resp;

    resp.addHeader("Set-Cookie", "id=123");
    resp.addHeader("Set-Cookie", "name=Tom");

    string result = resp.serialize();

    auto values = getHeaderValues(result, "set-cookie");

    assert(values.size() == 2);
    assert(values[0] == "id=123");
    assert(values[1] == "name=Tom");

    // 测试覆盖整个 vector
    resp.setHeader("Set-Cookie", {"id=456"});

    result = resp.serialize();
    values = getHeaderValues(result, "set-cookie");

    assert(values.size() == 1);
    assert(values[0] == "id=456");

    cout << "testAddHeader PASS\n";
}

// 6. Header 大小写处理
void testHeaderCase(){
    http_response resp;

    resp.setHeader("Content-Type", {"text/html"});
    resp.setHeader("CONTENT-TYPE", {"application/json"});

    resp.addHeader("Set-Cookie", "session=AbCd123");
    resp.addHeader("SET-COOKIE", "Name=Tom");

    string result = resp.serialize();

    auto types = getHeaderValues(result, "content-type");
    auto cookies = getHeaderValues(result, "set-cookie");

    assert(types.size() == 1);
    assert(types[0] == "application/json");

    assert(cookies.size() == 2);

    // 验证 value 没有被转换为小写
    assert(cookies[0] == "session=AbCd123");
    assert(cookies[1] == "Name=Tom");

    assert(result.find("\r\nContent-Type:") == string::npos);
    assert(result.find("\r\nCONTENT-TYPE:") == string::npos);

    cout << "testHeaderCase PASS\n";
}

// 7. Body 内容与长度
void testBody(){
    http_response resp;

    resp.setBody("HelloWorld");

    assert(resp.getLength() == 10);
    assert(getResponseBody(resp.serialize()) == "HelloWorld");

    // 重新设置 body
    resp.setBody("Hello");

    assert(resp.getLength() == 5);
    assert(getResponseBody(resp.serialize()) == "Hello");

    cout << "testBody PASS\n";
}

// 8. 空 Body
void testEmptyBody(){
    http_response resp;

    resp.setBody("Hello");
    resp.setBody("");

    resp.setHeader("Content-Length", {"0"});

    string result = resp.serialize();

    assert(resp.getLength() == 0);
    assert(getResponseBody(result).empty());

    auto values = getHeaderValues(result, "content-length");

    assert(values.size() == 1);
    assert(values[0] == "0");

    cout << "testEmptyBody PASS\n";
}

// 9. 完整 HTTP 响应
void testSerialize(){
    http_response resp;

    resp.setVersion("HTTP/1.1");
    resp.setState(200, "OK");
    resp.setBody("Hello");

    resp.setHeader("Content-Type", {"text/plain"});
    resp.setHeader("Content-Length",
                   {to_string(resp.getLength())});
    resp.setHeader("Connection", {"close"});

    string result = resp.serialize();

    assert(result.find("HTTP/1.1 200 OK\r\n") == 0);

    auto types = getHeaderValues(result, "content-type");
    auto lengths = getHeaderValues(result, "content-length");
    auto connections = getHeaderValues(result, "connection");

    assert(types.size() == 1);
    assert(types[0] == "text/plain");

    assert(lengths.size() == 1);
    assert(lengths[0] == "5");

    assert(connections.size() == 1);
    assert(connections[0] == "close");

    assert(getResponseBody(result) == "Hello");

    cout << "testSerialize PASS\n";
}

// 10. 多次序列化
void testRepeatedSerialize(){
    http_response resp;

    resp.setBody("Hello");
    resp.setHeader("Content-Length", {"5"});
    resp.setHeader("Content-Type", {"text/plain"});

    string first = resp.serialize();
    string second = resp.serialize();
    string third = resp.serialize();

    assert(first == second);
    assert(second == third);

    // 验证没有重复添加 Content-Length
    auto values = getHeaderValues(third, "content-length");

    assert(values.size() == 1);
    assert(values[0] == "5");

    cout << "testRepeatedSerialize PASS\n";
}

// 11. reset 测试
void testReset(){
    http_response resp;

    resp.setVersion("HTTP/1.0");
    resp.setState(404, "Not Found");
    resp.setBody("Not Found");
    resp.setHeader("Content-Type", {"text/plain"});
    resp.setHeader("Content-Length", {"9"});

    resp.reset();

    assert(resp.getLength() == 0);
    assert(resp.serialize() == "HTTP/1.1 200 OK\r\n\r\n");

    // reset 后重新构造响应
    resp.setState(200, "OK");
    resp.setBody("Hello");
    resp.setHeader("Content-Length", {"5"});

    string result = resp.serialize();

    assert(getResponseBody(result) == "Hello");
    assert(resp.getLength() == 5);

    auto values = getHeaderValues(result, "content-length");

    assert(values.size() == 1);
    assert(values[0] == "5");

    cout << "testReset PASS\n";
}

int main(){
    testDefault();
    testState();
    testVersion();
    testSetHeader();
    testAddHeader();
    testHeaderCase();
    testBody();
    testEmptyBody();
    testSerialize();
    testRepeatedSerialize();
    testReset();

    cout << "\nAll 11 tests passed!\n";

    return 0;
}