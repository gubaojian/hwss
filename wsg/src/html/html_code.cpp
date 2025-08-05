//
// Created by efurture on 25-7-22.
//

#include "html_code.h"
#include <iostream>
#include <string>

namespace wsg {
    namespace html {
        const std::string& clientQueryConnPageHtml() {
            std::cout << "hello init " << std::endl;
            static  const std::string htmlPageCode = R"(

<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <title>client连接查询</title>
        <style>
            body {
                font-family: Arial,sans-serif;
                padding: 10px;
                text-align: center
            }

            .search-container {
                max-width: 600px;
                margin: 5px auto
            }

            h2 {
                color: #333;
                margin-bottom: 8px
            }

            .search-box {
                display: flex;
                width: 100%;
                margin-top:8px;
            }

            input {
                flex: 1;
                padding: 10px;
                border: 1px solid #ddd;
                border-radius: 4px 0 0 4px;
                font-size: 16px
            }

            .button-container {
                margin: 5px auto
            }

            button {
                padding: 10px 20px;
                background-color: #4caf50;
                color: #fff;
                border: none;
                border-radius: 4px;
                cursor: pointer;
                font-size: 16px
            }

            button:hover {
                background-color: #45a049
            }

            .results {
                margin-top: 30px;
                text-align: left
            }

            .json {
                display: block;
                width: 600px;
                max-width: 100%;
                text-align: left;
                tab-size: 4;
                white-space: pre; /* 保留所有空格和换行 */
                padding: 1em;
                background: #f5f5f5;
                border-radius: 4px;
                overflow-x: auto; /* 处理长内容横向滚动 */
            }
            .
        </style>
<body>
<div class="search-container">
    <h2>client连接查询</h2>
    <div class="search-box">
        <input type="text" id="search-input"
               value=""
               placeholder="输入连接标识符connId">
    </div>
    <div class="search-box">
        <input type="password" id="pwd-input"
               value=""
               placeholder="输入工具使用密码">
    </div>
    <div class="button-container">
        <button id="search-button">查询</button>
    </div>
    <pre>
   <code id="search-results" class="json">
    </code>
   </pre>
</div>
<script>
    function sendAjax(url, callback) {
        // 创建 XMLHttpRequest 对象
        const xhr = new XMLHttpRequest();
        xhr.open('GET', url, true);
        xhr.setRequestHeader('Content-Type', 'application/json');
        xhr.onreadystatechange = function() {
            // readyState 4 表示请求完成，status 200 表示成功
            if (xhr.readyState === 4 && xhr.status === 200) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    if (callback) {
                        callback(JSON.stringify(response, null, 4))
                    }
                } catch (e) {
                    alert('parse json error:' + e.toString());
                }
            } else if (xhr.readyState === 4) {
                alert('request status error: ' + xhr.status);
            }
        };
        xhr.send();
    }
    document.getElementById('search-button').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
</script>
</body>
</html>


        )";
            return htmlPageCode;
        }


        const std::string& adminQueryConnPageHtml() {
          static const std::string adminQueryConnPageHtml = R"(



<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <title>admin连接查询</title>
        <style>
            body {
                font-family: Arial,sans-serif;
                padding: 10px;
                text-align: center
            }

            .search-container {
                max-width: 600px;
                margin: 5px auto
            }

            h2 {
                color: #333;
                margin-bottom: 8px
            }

            .search-box {
                display: flex;
                width: 100%;
                margin-top:8px;
            }

            input {
                flex: 1;
                padding: 10px;
                border: 1px solid #ddd;
                border-radius: 4px 0 0 4px;
                font-size: 16px
            }

            .button-container {
                margin: 5px auto
            }

            button {
                padding: 10px 20px;
                background-color: #4caf50;
                color: #fff;
                border: none;
                border-radius: 4px;
                cursor: pointer;
                font-size: 16px
            }

            button:hover {
                background-color: #45a049
            }

            .results {
                margin-top: 30px;
                text-align: left
            }

            .json {
                display: block;
                width: 600px;
                max-width: 100%;
                text-align: left;
                tab-size: 4;
                white-space: pre; /* 保留所有空格和换行 */
                padding: 1em;
                background: #f5f5f5;
                border-radius: 4px;
                overflow-x: auto; /* 处理长内容横向滚动 */
            }
            .
        </style>
<body>
<div class="search-container">
    <h2>admin连接查询</h2>
    <div class="search-box">
        <input type="text" id="search-input"
               value=""
               placeholder="输入连接标识符connId（admin/client）">
    </div>
    <div class="search-box">
        <input type="text" id="app-id-input"
               value=""
               placeholder="输入client的appId">
    </div>
    <div class="search-box">
        <input type="password" id="pwd-input"
               value=""
               placeholder="输入工具使用密码">
    </div>
    <div class="button-container">
        <button id="search-button">查询</button>
        <button id="search-button-all">查询所有</button>
        <button id="search-client-server-all">查询转发admin连接</button>
    </div>
    <pre>
   <code id="search-results" class="json">
    </code>
   </pre>
</div>
<script>
    function sendAjax(url, callback) {
        // 创建 XMLHttpRequest 对象
        const xhr = new XMLHttpRequest();
        xhr.open('GET', url, true);
        xhr.setRequestHeader('Content-Type', 'application/json');
        xhr.onreadystatechange = function() {
            // readyState 4 表示请求完成，status 200 表示成功
            if (xhr.readyState === 4 && xhr.status === 200) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    if (callback) {
                        callback(JSON.stringify(response, null, 4))
                    }
                } catch (e) {
                    alert('parse json error:' + e.toString());
                }
            } else if (xhr.readyState === 4) {
                alert('request status error: ' + xhr.status);
            }
        };
        xhr.send();
    }
    document.getElementById('search-button').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
    document.getElementById('search-button-all').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?type=queryAll&connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
    document.getElementById('search-client-server-all').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var appId = document.getElementById('app-id-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();

        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?type=queryDispatchAdmin&connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd + "&appId=" + appId;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
</script>
</body>
</html>



        )";
            return adminQueryConnPageHtml;
        }


        const std::string&  slotQueryConnPageHtml() {
            static      const std::string slotQueryConnPageHtml = R"(




<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <title>slot连接查询</title>
        <style>
            body {
                font-family: Arial,sans-serif;
                padding: 10px;
                text-align: center
            }

            .search-container {
                max-width: 600px;
                margin: 5px auto
            }

            h2 {
                color: #333;
                margin-bottom: 8px
            }

            .search-box {
                display: flex;
                width: 100%;
                margin-top:8px;
            }

            input {
                flex: 1;
                padding: 10px;
                border: 1px solid #ddd;
                border-radius: 4px 0 0 4px;
                font-size: 16px
            }

            .button-container {
                margin: 5px auto
            }

            button {
                padding: 10px 20px;
                background-color: #4caf50;
                color: #fff;
                border: none;
                border-radius: 4px;
                cursor: pointer;
                font-size: 16px
            }

            button:hover {
                background-color: #45a049
            }

            .results {
                margin-top: 30px;
                text-align: left
            }

            .json {
                display: block;
                width: 600px;
                max-width: 100%;
                text-align: left;
                tab-size: 4;
                white-space: pre; /* 保留所有空格和换行 */
                padding: 1em;
                background: #f5f5f5;
                border-radius: 4px;
                overflow-x: auto; /* 处理长内容横向滚动 */
            }
            .
        </style>
<body>
<div class="search-container">
    <h2>slot连接查询</h2>
    <div class="search-box">
        <input type="text" id="search-input"
               value=""
               placeholder="输入连接标识符connId（slot）">
    </div>
    <div class="search-box">
        <input type="text" id="app-id-input"
               value=""
               placeholder="输入slot的appId">
    </div>
    <div class="search-box">
        <input type="password" id="pwd-input"
               value=""
               placeholder="输入工具使用密码">
    </div>
    <div class="button-container">
        <button id="search-button">查询</button>
        <button id="search-button-all">查询所有</button>
    </div>
    <pre>
   <code id="search-results" class="json">
    </code>
   </pre>
</div>
<script>
    function sendAjax(url, callback) {
        // 创建 XMLHttpRequest 对象
        const xhr = new XMLHttpRequest();
        xhr.open('GET', url, true);
        xhr.setRequestHeader('Content-Type', 'application/json');
        xhr.onreadystatechange = function() {
            // readyState 4 表示请求完成，status 200 表示成功
            if (xhr.readyState === 4 && xhr.status === 200) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    if (callback) {
                        callback(JSON.stringify(response, null, 4))
                    }
                } catch (e) {
                    alert('parse json error:' + e.toString());
                }
            } else if (xhr.readyState === 4) {
                alert('request status error: ' + xhr.status);
            }
        };
        xhr.send();
    }
    document.getElementById('search-button').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });

    document.getElementById('search-button-all').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?type=queryAll&connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });


</script>
</body>
</html>




      )";
            return slotQueryConnPageHtml;
        }


        const std::string& pusherQueryConnPageHtml() {
            static const std::string pusherQueryConnPageHtml = R"(


<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <title>pusher连接查询</title>
        <style>
            body {
                font-family: Arial,sans-serif;
                padding: 10px;
                text-align: center
            }

            .search-container {
                max-width: 600px;
                margin: 5px auto
            }

            h2 {
                color: #333;
                margin-bottom: 8px
            }

            .search-box {
                display: flex;
                width: 100%;
                margin-top:8px;
            }

            input {
                flex: 1;
                padding: 10px;
                border: 1px solid #ddd;
                border-radius: 4px 0 0 4px;
                font-size: 16px
            }

            .button-container {
                margin: 5px auto
            }

            button {
                padding: 10px 20px;
                background-color: #4caf50;
                color: #fff;
                border: none;
                border-radius: 4px;
                cursor: pointer;
                font-size: 16px
            }

            button:hover {
                background-color: #45a049
            }

            .results {
                margin-top: 30px;
                text-align: left
            }

            .json {
                display: block;
                width: 600px;
                max-width: 100%;
                text-align: left;
                tab-size: 4;
                white-space: pre; /* 保留所有空格和换行 */
                padding: 1em;
                background: #f5f5f5;
                border-radius: 4px;
                overflow-x: auto; /* 处理长内容横向滚动 */
            }
            .
        </style>
<body>
<div class="search-container">
    <h2>pusher连接查询</h2>
    <div class="search-box">
        <input type="text" id="search-input"
               value=""
               placeholder="输入连接标识符connId（pusher）">
    </div>
    <div class="search-box">
        <input type="text" id="app-id-input"
               value=""
               placeholder="输入pusher的appId">
    </div>
    <div class="search-box">
        <input type="password" id="pwd-input"
               value=""
               placeholder="输入工具使用密码">
    </div>
    <div class="button-container">
        <button id="search-button">查询</button>
        <button id="search-button-all">查询所有</button>
    </div>
    <pre>
   <code id="search-results" class="json">
    </code>
   </pre>
</div>
<script>
    function sendAjax(url, callback) {
        // 创建 XMLHttpRequest 对象
        const xhr = new XMLHttpRequest();
        xhr.open('GET', url, true);
        xhr.setRequestHeader('Content-Type', 'application/json');
        xhr.onreadystatechange = function() {
            // readyState 4 表示请求完成，status 200 表示成功
            if (xhr.readyState === 4 && xhr.status === 200) {
                try {
                    const response = JSON.parse(xhr.responseText);
                    if (callback) {
                        callback(JSON.stringify(response, null, 4))
                    }
                } catch (e) {
                    alert('parse json error:' + e.toString());
                }
            } else if (xhr.readyState === 4) {
                alert('request status error: ' + xhr.status);
            }
        };
        xhr.send();
    }
    document.getElementById('search-button').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
    document.getElementById('search-button-all').addEventListener('click', function() {
        var searchTerm = document.getElementById('search-input').value.trim();
        var pwd = document.getElementById('pwd-input').value.trim();
        var href = window.location.href.split("?")[0];
        if (href.endsWith(".htm")) {
            href = href.substring(0, href.length - 4) + ".json";
        }
        var url = href + "?type=queryAll&connId=" +  searchTerm + "&diagnosticToolPwd=" + pwd;
        sendAjax(url, function (response) {
            document.getElementById("search-results").textContent = response;
        });
    });
</script>
</body>
</html>


)";
            return pusherQueryConnPageHtml;
        }



    }
}

