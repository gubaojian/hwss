cd third_party/

if [[ ! -d "uWebSockets" ]]; then
    echo "clone code"
    rm -rf uWebSockets
    git clone -b bugfix git@github.com:gubaojian/uWebSockets.git
else
    echo "code has clone"
fi


echo "init git submodule"

cd  uWebSockets
git submodule init
git submodule update

cd uSockets
git submodule init
git submodule update

## use openssl
## cd boringssl
## git submodule init
## git submodule update


## 代理下载代码
## export https_proxy=http://127.0.0.1:7890 http_proxy=http://127.0.0.1:7890 all_proxy=socks5://127.0.0.1:7890
