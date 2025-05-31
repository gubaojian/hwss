## 把boost 1.79.0 和 openssl 3.5.0 安装到 third_party/build 目录
boost安装到third_party/build/boost 
openssl安装到third_party/build/openssl

https://www.boost.org/releases/1.79.0/ 

下载boost 1.79.0，解压：
运行  ./bootstrap.sh

./b2 install --prefix=/Users/efurture/hwssgit/wsgbus/third_party/build/boost 

https://github.com/openssl/openssl/releases

https://github.com/openssl/openssl/blob/master/NOTES-UNIX.md

下载openssl 3.5.0 解压：

./Configure --prefix=/Users/efurture/hwssgit/wsgbus/third_party/build/openssl

make -j4 install

## git clone下载uWebsockets放到third_party目录, 目录名字为 uWebSockets

cd third_party
git clone git@github.com:gubaojian/uWebSockets.git

运行 初始化子工程
./deps_init.sh 
./deps_build.sh 

## 

## 然后运行 build.sh 编译



## 问题排查：

ps aux | grep wsgbus

lsof -p 28361 | wc -l

mac client连接超过256后，不能再创建连接. 要关闭连接