## 把boost 1.79.0 和 openssl 3.5.0 安装到 /home/efurture/wsgdeps 目录
boost安装到/home/efurture/wsgdeps/boost 
openssl安装到/home/efurture/wsgdeps/openssl

https://www.boost.org/releases/1.79.0/ 

下载boost 1.79.0，解压：
运行  ./bootstrap.sh

./b2 install --prefix=/home/efurture/wsgdeps/boost 

https://github.com/openssl/openssl/releases

https://github.com/openssl/openssl/blob/master/NOTES-UNIX.md

下载openssl 3.5.0 解压：

./Configure --prefix=/home/efurture/wsgdeps/openssl

make -j4 install

## 修改config.sh 
配置安装目录：
export OPENSSL_DIR="/home/efurture/wsgdeps/openssl"
export BOOST_DIR="/home/efurture/wsgdeps/boost"

## git clone下载uWebsockets放到third_party目录, 目录名字为 uWebSockets

cd third_party
git clone git@github.com:gubaojian/uWebSockets.git

## 运行 初始化子工程
./deps_init.sh 
./deps_build.sh 
## 

## 然后运行 build.sh 编译

## 生成xcode工程
sh xcode.sh


## 问题排查：

ps aux | grep wsgbus

lsof -p 28361 | wc -l

mac client连接超过256后，不能再创建连接. 要关闭连接

## 用boringssl包会减少4mb左右。openssl包比较大，但可维护性也好。暂时忽略。
