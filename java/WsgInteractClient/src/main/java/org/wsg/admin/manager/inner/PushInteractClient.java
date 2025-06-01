package org.wsg.admin.manager.inner;

import com.alibaba.fastjson2.JSON;
import org.java_websocket.WebSocket;
import org.java_websocket.WebSocketImpl;
import org.wsg.admin.manager.ProtocolKeys;
import org.wsg.admin.manager.ProtocolValues;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import org.java_websocket.util.Charsetfunctions;

import java.net.SocketException;
import java.net.URI;
import java.nio.ByteBuffer;
import java.util.*;
import java.util.concurrent.Executor;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * 用json格式进行交互，但以二进制形式发送，二进制可以兼容文本，但跳过了编解码效率。
 * 二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
 * push client仅发送消息，无接收消息。
 * */
public class PushInteractClient extends WebSocketClient {
     private Executor packExecutor;
    private volatile Timer timer;
    private volatile LinkedList<String> cacheQueue;
    private volatile boolean isShutdown = false;
    //消息多时，60秒内，pong来不及响应时把message回应当做pong
    private int messageAsPongCount = 0;

    public PushInteractClient(URI serverUri) {
        super(serverUri);
        // 发送尽量保证同一个connId的消息，发送的有序性.
        // 如果效率优先可增加线程池处理数量。或者connId进行线程池绑定，增加效率处理。
        // 如果server push场景，可增加处理数量。把有序性要求降低一些。
        this.packExecutor = Executors.newSingleThreadExecutor();
        this.cacheQueue = new LinkedList<>();
    }

    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        synchronized (cacheQueue) {
            try {
                getSocket().setSoTimeout(120*1000);
            } catch (SocketException e) {
                throw new RuntimeException(e);
            }
            for(String packMessage : cacheQueue) {
                sendJSONMessageAsBinary(packMessage);
            }
            cacheQueue.clear();
        }
    }

    @Override
    public void onMessage(String packMessage) {
       //push client仅发送消息，无接收消息。
        markMessageActionAsPong();
    }
    @Override
    public void onMessage(ByteBuffer bytes) {
        //push client仅发送消息，无接收消息。
        markMessageActionAsPong();
    }


    @Override
    public void onClose(int i, String s, boolean b) {
        System.out.println("PushInteractClient connection close "  + s);
        if (!isShutdown) {
            connectLatter();
        }
    }

    @Override
    public void onError(Exception e) {
        System.out.println("PushInteractClient connection onError "  + e);
        if (!isShutdown) {
            connectLatter();
        }
    }

    /**
     * 服务器数量不多，连接数量不大，
     * 有可能网络抖动导致连接断开，因此2-3秒连接即可。
     * */
    private void connectLatter() {
        if (timer != null) {
            timer.cancel();
        }
        timer = new Timer();
        timer.schedule(new TimerTask() {
            @Override
            public void run() {
                reconnect();
                timer = null;
            }
        }, 1500 + ((int)(1500*Math.random())));
    }

    private void shutExecutors() {
        if (packExecutor instanceof ExecutorService) {
            ((ExecutorService) packExecutor).shutdown();
        }
    }

    public void shutDown() {
        isShutdown = true;
        shutExecutors();
        close();
    }

    public void sendTextMessage(String wsgId, String connId, String message) {
        if (isShutdown()) {
            return;
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.MSG, message);
        source.put(ProtocolKeys.WSGID, wsgId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_TEXT_MESSAGE);
        checkSource(source);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    public void sendBinaryMessage(String wsgId, String connId, byte[] message) {
        if (isShutdown()) {
            return;
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.WSGID, wsgId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_BINARY_MESSAGE);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    String base64Message = Base64.getEncoder().encodeToString(message);
                    source.put(ProtocolKeys.MSG, base64Message);
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    public void closeWsgClientConn(String wsgId, String connId, String reason) {
        if (!isShutdown()) {
            return;
        }
        if (reason == null) {
            reason = " close ws by server";
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.WSGID, wsgId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_CLOSE);
        source.put(ProtocolKeys.MSG, reason);
        checkSource(source);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    private void checkSource(Map<String,String> source) {
        if (source.get(ProtocolKeys.WSGID) == null) {
            throw new IllegalArgumentException("wsgId should be in source map");
        }
        if (source.get(ProtocolKeys.CONNID) == null) {
            throw new IllegalArgumentException("connId should be in source map");
        }
        if (source.get(ProtocolKeys.ACTION) == null) {
            throw new IllegalArgumentException("action should be in source map");
        }
        if (source.get(ProtocolKeys.MSG) == null) {
            throw new IllegalArgumentException("msg should be in source map");
        }
    }


    private void sendPackMessage(String packMessage) {
        if (isOpen()) {
            sendJSONMessageAsBinary(packMessage);
        } else {
            synchronized (cacheQueue) {
                cacheQueue.push(packMessage);
                while (cacheQueue.size() > 1024*1024) {
                    cacheQueue.pop();
                }
            }
        }
    }

    /**
     * use binary faster than test. Draft_6455 createFrame Code, Skip Valid UTF8
     * */
    private void sendJSONMessageAsBinary(String utf8Message) {
        markMessageActionAsPong();
        send(Charsetfunctions.utf8Bytes(utf8Message));
    }

    private void markMessageActionAsPong() {
        if (messageAsPongCount > 128) {
            WebSocket engine = getConnection();
            if (engine instanceof WebSocketImpl) {
                ((WebSocketImpl) engine).updateLastPong();
            }
            messageAsPongCount = 0;
        }
        messageAsPongCount++;
    }

    public boolean isShutdown() {
        return isShutdown;
    }

    public void setShutdown(boolean shutdown) {
        isShutdown = shutdown;
    }

    public Executor getPackExecutor() {
        return packExecutor;
    }

    public void setPackExecutor(Executor packExecutor) {
        this.packExecutor = packExecutor;
    }

    public LinkedList<String> getCacheQueue() {
        return cacheQueue;
    }

    public void setCacheQueue(LinkedList<String> cacheQueue) {
        this.cacheQueue = cacheQueue;
    }


}
