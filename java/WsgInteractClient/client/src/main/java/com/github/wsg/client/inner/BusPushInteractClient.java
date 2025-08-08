package com.github.wsg.client.inner;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.protocol.PackerProtocol;
import com.github.wsg.client.inner.protocol.UnPackerProtocol;
import com.github.wsg.client.inner.protocol.io.ThreadLocalSharedBuffer;
import org.java_websocket.WebSocket;
import org.java_websocket.WebSocketImpl;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.SocketException;
import java.net.URI;
import java.nio.ByteBuffer;
import java.util.*;

/**
 *  推送到消息总线，由消息总线进行消息分发。
 *  用packExecutor会导致消息都放到队列中，消息堆积时内存占用内存过大。序列化开销导致性能会卡在packExecutor也会影响性能。
 *  通过去掉packExecutor限制，通过序列化性能来限制发送速率来解决这个问题，并且解除序列化瓶颈。
 *  发送尽量保证同一个connId的消息，发送的有序性.
 *  如果效率优先可增加线程池处理数量。或者connId进行线程池绑定，增加效率处理。
 *  如果server push场景，可增加处理数量。把有序性要求降低一些。
 *  org.wsg.admin.manager.inner.BusPushInteractClient@c6bd517BusPushInteractClient connection close 1006 reason The connection was closed because the other endpoint did not respond with a pong in time. For more information check:
 *  https://github.com/TooTallNate/Java-WebSocket/wiki/Lost-connection-detection
 * org.wsg.admin.manager.inner.BusPushInteractClient@4e2a0b0dBusPushInteractClient connection close 1006 reason The connection was closed because the other endpoint did not respond with a pong in time. For more information check:
 * https://github.com/TooTallNate/Java-WebSocket/wiki/Lost-connection-detection
 * */
public class BusPushInteractClient extends WebSocketConnClient {
    private volatile Timer timer;
    private volatile LinkedList<byte[]> cacheQueue;
    private volatile boolean isShutdown = false;
    //消息多时，60秒内，pong来不及响应时把message回应当做pong
    private int messageAsPongCount = 0;
    UnPackerProtocol unPackerProtocol;
    PackerProtocol packerProtocol;

    public BusPushInteractClient(ConnConfig connConfig) {
        super(connConfig);
        this.cacheQueue = new LinkedList<>();
        this.unPackerProtocol = new UnPackerProtocol();
        this.packerProtocol = new PackerProtocol();
    }

    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        synchronized (cacheQueue) {
            try {
                getSocket().setSoTimeout(120*1000);
            } catch (SocketException e) {
                throw new RuntimeException(e);
            }
            for(byte[] packMessage : cacheQueue) {
                sendPackBinaryMessage(packMessage);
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
        System.out.println(this + "BusPushInteractClient connection close " + i + " reason " + s);
        if (!isShutdown) {
            connectLatter();
        }
    }

    @Override
    public void onError(Exception e) {
        System.out.println(this + " BusPushInteractClient connection onError "  + e);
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

    }

    public void shutDown() {
        isShutdown = true;
        shutExecutors();
        synchronized (cacheQueue) {
            cacheQueue.clear();
        }
        close();
    }

    public void sendTextMessage(String wsgId, String connId, String message) {
        if (isShutdown()) {
            return;
        }
        ThreadLocalSharedBuffer packMessage = packerProtocol.packText(wsgId, connId, message);
        sendPackMessage(packMessage);
    }

    public void sendPackBinaryMessage(String wsgId, String connId, byte[] message) {
        if (isShutdown()) {
            return;
        }
        ThreadLocalSharedBuffer packMessage = packerProtocol.packBinary(wsgId, connId, message);
        sendPackMessage(packMessage);
    }

    public void closeWsgClientConn(String wsgId, String connId, String reason) {
        if (!isShutdown()) {
            return;
        }
        if (reason == null || reason.isEmpty()) {
            reason = " close ws by bus pusher";
        }
        byte[] packMessage = packerProtocol.packJsonClose(wsgId, connId, reason);
        sendPackMessage(packMessage);
    }


    private void sendPackMessage(ThreadLocalSharedBuffer packMessage) {
        if (isOpen()) {
            sendPackBinaryMessage(packMessage);
        } else {
            synchronized (cacheQueue) {
                cacheQueue.push(packMessage.toNoneShareBuffer());
                while (cacheQueue.size() > 1024*1024) {
                    cacheQueue.pop();
                }
            }
        }
    }

    private void sendPackMessage(byte[] packMessage) {
        if (isOpen()) {
            sendPackBinaryMessage(packMessage);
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
     *  Draft_6455 binary message can Skip Valid UTF8, which is faster then text
     * */
    private void sendPackBinaryMessage(ThreadLocalSharedBuffer packMessage) {
        markMessageActionAsPong();
        send(ByteBuffer.wrap(packMessage.getSharedBuffer(), packMessage.getOffset(), packMessage.getLength()));
    }

    private void sendPackBinaryMessage(byte[] packMessage) {
        markMessageActionAsPong();
        send(packMessage);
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

    public LinkedList<byte[]> getCacheQueue() {
        return cacheQueue;
    }

    public void setCacheQueue(LinkedList<byte[]> cacheQueue) {
        this.cacheQueue = cacheQueue;
    }


}
