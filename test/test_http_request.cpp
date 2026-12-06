#include "http_request.h"
#include <cassert>
#include <iostream>
#include <string>
#include <string_view>

using namespace std;

// 1. 普通 GET 请求
void testGet(){
    http_request req;
    string_view mess =
        "GET /index.html HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Connection: close\r\n"
        "\r\n";

    req.parse(mess);

    assert(req.isComplete());
    assert(!req.isFailed());
    assert(req.getMethod() == "GET");
    assert(req.getPath() == "/index.html");
    assert(req.getHeaders().at("host")[0] == "localhost");
    assert(req.getBody().empty());
    assert(mess.empty());

    cout << "testGet PASS\n";
}

// 2. 带查询参数的请求
void testQuery(){
    http_request req;
    string_view mess =
        "GET /search?id=123&name=test HTTP/1.1\r\n"
        "Host: localhost\r\n\r\n";

    req.parse(mess);

    assert(req.isComplete());
    assert(req.getPath() == "/search");

    cout << "testQuery PASS\n";
}

// 3. POST 请求
void testPost(){
    http_request req;
    string_view mess =
        "POST /submit HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "Hello";

    req.parse(mess);

    assert(req.isComplete());
    assert(req.getMethod() == "POST");
    assert(req.getPath() == "/submit");
    assert(req.getBody() == "Hello");
    assert(mess.empty());

    cout << "testPost PASS\n";
}

// 4. Content-Length 为 0
void testEmptyBody(){
    http_request req;
    string_view mess =
        "POST /submit HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 0\r\n\r\n";

    req.parse(mess);

    assert(req.isComplete());
    assert(req.getBody().empty());

    cout << "testEmptyBody PASS\n";
}

// 5. 重复 Header、大小写及空白处理
void testHeaders(){
    http_request req;
    string_view mess =
        "GET / HTTP/1.1\r\n"
        "HOST: localhost\r\n"
        "Accept: text/html\r\n"
        "accept: application/json\r\n"
        "Connection: \tclose \t\r\n\r\n";

    req.parse(mess);

    assert(req.isComplete());

    auto &h = req.getHeaders();

    assert(h.at("host")[0] == "localhost");
    assert(h.at("accept").size() == 2);
    assert(h.at("accept")[0] == "text/html");
    assert(h.at("accept")[1] == "application/json");
    assert(h.at("connection")[0] == "close");

    cout << "testHeaders PASS\n";
}

// 辅助函数：模拟 TCP 分段接收
void feed(http_request &req, string &buffer,
          string_view data){
    buffer.append(data);

    string_view mess(buffer);
    req.parse(mess);

    // 删除已经被解析器消费的数据
    size_t consumed = buffer.size() - mess.size();
    buffer.erase(0, consumed);
}

// 6. 请求行分段接收
void testIncompleteRequestLine(){
    http_request req;
    string buffer;

    feed(req, buffer, "GET /index");

    assert(!req.isComplete());
    assert(!req.isFailed());

    feed(req, buffer,
         ".html HTTP/1.1\r\n"
         "Host: localhost\r\n\r\n");

    assert(req.isComplete());
    assert(req.getPath() == "/index.html");
    assert(buffer.empty());

    cout << "testIncompleteRequestLine PASS\n";
}

// 7. Header 分段接收
void testIncompleteHeader(){
    http_request req;
    string buffer;

    feed(req, buffer,
         "GET / HTTP/1.1\r\n"
         "Host: local");

    assert(!req.isComplete());
    assert(!req.isFailed());

    feed(req, buffer, "host\r\n\r");

    assert(!req.isComplete());
    assert(!req.isFailed());

    feed(req, buffer, "\n");

    assert(req.isComplete());
    assert(req.getHeaders().at("host")[0] == "localhost");
    assert(buffer.empty());

    cout << "testIncompleteHeader PASS\n";
}

// 8. Body 分段接收
void testIncompleteBody(){
    http_request req;
    string buffer;

    feed(req, buffer,
         "POST /submit HTTP/1.1\r\n"
         "Host: localhost\r\n"
         "Content-Length: 10\r\n\r\n"
         "Hello");

    assert(!req.isComplete());
    assert(!req.isFailed());

    feed(req, buffer, "World");

    assert(req.isComplete());
    assert(req.getBody() == "HelloWorld");
    assert(buffer.empty());

    cout << "testIncompleteBody PASS\n";
}

// 9. 空 Header
void testEmptyHeader(){
    http_request req;
    string_view mess =
        "GET / HTTP/1.1\r\n\r\n";

    req.parse(mess);

    assert(req.isFailed());

    cout << "testEmptyHeader PASS\n";
}

// 10. 不支持的请求方法
void testInvalidMethod(){
    http_request req;
    string_view mess =
        "ABC / HTTP/1.1\r\n"
        "Host: localhost\r\n\r\n";

    req.parse(mess);

    assert(req.isFailed());

    cout << "testInvalidMethod PASS\n";
}

// 11. 不支持的 HTTP 版本
void testInvalidVersion(){
    http_request req;
    string_view mess =
        "GET / HTTP/1.0\r\n"
        "Host: localhost\r\n\r\n";

    req.parse(mess);

    assert(req.isFailed());

    cout << "testInvalidVersion PASS\n";
}

// 12. 非法 Content-Length
void testInvalidLength(){
    const string lengths[] = {
        "abc",
        "123abc",
        "-5",
        "",
        "999999999999999999999999999999"
    };

    for(const auto &len : lengths){
        http_request req;

        string buffer =
            "POST / HTTP/1.1\r\n"
            "Host: localhost\r\n"
            "Content-Length: " + len + "\r\n\r\n";

        string_view mess(buffer);
        req.parse(mess);

        assert(req.isFailed());
    }

    cout << "testInvalidLength PASS\n";
}

// 13. 重复 Content-Length
void testRepeatedLength(){
    http_request req;
    string_view mess =
        "POST / HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 5\r\n"
        "Content-Length: 10\r\n\r\n"
        "HelloWorld";

    req.parse(mess);

    assert(req.isFailed());

    cout << "testRepeatedLength PASS\n";
}

// 14. 不支持 Transfer-Encoding
void testTransferEncoding(){
    http_request req;
    string_view mess =
        "POST / HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Transfer-Encoding: chunked\r\n\r\n"
        "5\r\nHello\r\n0\r\n\r\n";

    req.parse(mess);

    assert(req.isFailed());

    cout << "testTransferEncoding PASS\n";
}

// 15. 连续两个 HTTP 请求及 reset
void testMultipleRequests(){
    http_request req;
    string_view mess =
        "POST /first HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 5\r\n\r\n"
        "Hello"
        "GET /second HTTP/1.1\r\n"
        "Host: localhost\r\n\r\n";

    req.parse(mess);

    assert(req.isComplete());
    assert(req.getPath() == "/first");
    assert(req.getBody() == "Hello");
    assert(!mess.empty());

    req.reset();

    assert(!req.isComplete());
    assert(!req.isFailed());
    assert(req.getBody().empty());
    assert(req.getHeaders().empty());

    req.parse(mess);

    assert(req.isComplete());
    assert(req.getPath() == "/second");
    assert(req.getMethod() == "GET");
    assert(req.getBody().empty());
    assert(mess.empty());

    cout << "testMultipleRequests PASS\n";
}

// 16. 遍历所有可能的 TCP 分段位置
void testAllSplitPositions(){
    string_view request =
        "POST /submit HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 10\r\n\r\n"
        "HelloWorld";

    for(size_t i = 0; i < request.size(); i++){
        http_request req;
        string buffer;

        feed(req, buffer, request.substr(0, i));

        assert(!req.isComplete());
        assert(!req.isFailed());

        feed(req, buffer, request.substr(i));

        assert(req.isComplete());
        assert(req.getMethod() == "POST");
        assert(req.getPath() == "/submit");
        assert(req.getBody() == "HelloWorld");
        assert(buffer.empty());
    }

    cout << "testAllSplitPositions PASS\n";
}

int main(){
    testGet();
    testQuery();
    testPost();
    testEmptyBody();
    testHeaders();
    testIncompleteRequestLine();
    testIncompleteHeader();
    testIncompleteBody();
    testEmptyHeader();
    testInvalidMethod();
    testInvalidVersion();
    testInvalidLength();
    testRepeatedLength();
    testTransferEncoding();
    testMultipleRequests();
    testAllSplitPositions();

    cout << "\nAll 16 tests passed!\n";

    return 0;
}