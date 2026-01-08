package com.github.wsg.client.inner;

import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.protocol.PackerProtocol;
import com.github.wsg.client.inner.protocol.UnPackerProtocol;
import com.github.wsg.client.inner.protocol.io.ThreadLocalSharedBuffer;
import com.github.wsg.client.message.domain.BinaryMessage;
import com.github.wsg.client.message.domain.CloseMessage;
import com.github.wsg.client.message.domain.TextMessage;
import org.java_websocket.WebSocket;
import org.java_websocket.WebSocketImpl;
import com.github.wsg.client.OnMessageListener;
import org.java_websocket.handshake.ServerHandshake;

import java.nio.ByteBuffer;
import java.util.*;
import java.util.concurrent.*;
/**
 * 用json格式进行交互，但以二进制形式发送，二进制可以兼容文本，但跳过了编解码效率。
 * 二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持。
 * 发送尽量保证同一个connId的消息，发送的有序性.
 * 如果效率优先可增加线程池处理数量。或者connId进行线程池绑定，增加效率处理。
 * 如果server push场景，可增加处理数量。把有序性要求降低一些。
 * */
public class AdminInteractClient extends WebSocketConnClient {
    private Executor unpackExecutor; //
    private volatile OnMessageListener onMessageListener;
    private volatile Timer timer;
    private volatile LinkedList<byte[]> cacheQueue;
    private volatile boolean isShutdown = false;
    //消息多时，60秒内，pong来不及响应时把message回应当做pong
    private int messageAsPongCount = 0;
    private List<Executor> bizMessageExecutor;
    UnPackerProtocol unPackerProtocol;
    PackerProtocol packerProtocol;

    public AdminInteractClient(ConnConfig connConfig) {
        super(connConfig);
        //7-10万左右，已经满足要求。如果业务场景，需要更大并发，可增加个数。能达到20万年左右。
        //单线程处理消息暂时保证有序性, 如果需要并行执行消息处理，业务可创建自己线程池,根据connId负载均衡,
        this.unpackExecutor =  Executors.newSingleThreadExecutor();
        this.cacheQueue = new LinkedList<>();
        this.unPackerProtocol = new UnPackerProtocol();
        this.packerProtocol = new PackerProtocol();
    }



    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        super.onOpen(serverHandshake);
        synchronized (cacheQueue) {
            for(byte[] packMessage : cacheQueue) {
                sendPackBinaryMessage(packMessage);
            }
            cacheQueue.clear();
        }
    }

    @Override
    public void onMessage(String packMessage) {
        markMessageActionAsPong();
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    Map<String, Object> source = unPackerProtocol.jsonUnPack(packMessage);
                    dispatchMessageOnBizExecutor(source);
                }
            }
        });
    }
    @Override
    public void onMessage(ByteBuffer bytes) {
        markMessageActionAsPong();
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    Map<String, Object> source = unPackerProtocol.autoUnPack(bytes);
                    dispatchMessageOnBizExecutor(source);
                }
            }
        });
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

    @Override
    public void onClose(int i, String s, boolean b) {
        System.out.println(this + " AdminInteractClient connection close "  + s + i + " " + b);
        if (!isShutdown) {
            connectLatter();
        }
    }

    @Override
    public void onError(Exception e) {
        System.out.println(this + " AdminInteractClient connection onError "  + e);
        if (!isShutdown) {
            connectLatter();
        }
    }

    private void dispatchMessageOnBizExecutor(Map<String,Object> source) {
        // 保证消息的有序性
        Executor executor = getExecutorForMessage(source);
        executor.execute(new Runnable() {
            @Override
            public void run() {
                handleMessageOnBizExecutor(onMessageListener, source);
            }
        });
    }

    /**
     * 保证消息的有序性
     * */
    private void handleMessageOnBizExecutor(OnMessageListener innerOnMessageListener, Map<String,Object> source) {
        if (innerOnMessageListener == null) {
            return;
        }
        if (isShutdown()) {
            return;
        }
        String action = (String) source.get(WsgProtocolConstant.ACTION);
        if (WsgProtocolConstant.ACTION_TEXT_MSG.equals(action)) {
            String message = (String) source.get(WsgProtocolConstant.MSG);
            innerOnMessageListener.onTextMessage(message, source);
        } else if (WsgProtocolConstant.ACTION_BINARY_MSG.equals(action)) {
            byte[] binaryMessage = (byte[]) source.get(WsgProtocolConstant.MSG);
            innerOnMessageListener.onBinaryMessage(binaryMessage, source);
        } else if (WsgProtocolConstant.ACTION_ON_OPEN.equals(action)) {
            String connId = (String) source.get(WsgProtocolConstant.CONNID);
            innerOnMessageListener.onOpen(connId, source);
        } else if (WsgProtocolConstant.ACTION_ON_CLOSE.equals(action)) {
            String connId = (String) source.get(WsgProtocolConstant.CONNID);
            innerOnMessageListener.onClose(connId, source);
        }
    }


    private Executor getExecutorForMessage(Map<String,Object> source) {
        String connId = (String) source.get(WsgProtocolConstant.CONNID);
        if (connId != null) {
            int index = Math.abs(connId.hashCode()% bizMessageExecutor.size());
            Executor executor = bizMessageExecutor.get(index);
            return executor;
        } else {
            int num = (int)(Math.random()*65536);
            int index = Math.abs(num % bizMessageExecutor.size());
            Executor executor = bizMessageExecutor.get(index);
            return executor;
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
        if (unpackExecutor instanceof ExecutorService) {
            ((ExecutorService) unpackExecutor).shutdown();
        }
    }

    public void shutDown() {
        isShutdown = true;
        onMessageListener = null;
        shutExecutors();
        synchronized (cacheQueue) {
            cacheQueue.clear();
        }
        close();
    }

    public void sendTextMessage(TextMessage text) {
        if (isShutdown()) {
            return;
        }
        ThreadLocalSharedBuffer packMessage = packerProtocol.packText(text);
        sendPackMessage(packMessage);
    }

    public void sendPackBinaryMessage(BinaryMessage binary) {
        if (isShutdown()) {
            return;
        }
        ThreadLocalSharedBuffer packMessage = packerProtocol.packBinary(binary);
        sendPackMessage(packMessage);
    }

    public void closeWsgClientConn(CloseMessage closeMsg) {
        if (!isShutdown()) {
            return;
        }
        byte[] packMessage = packerProtocol.packJsonClose(closeMsg);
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

    public void setBizMessageExecutor(List<Executor> bizServiceExecutor) {
        this.bizMessageExecutor = bizServiceExecutor;
    }

    public Executor getUnpackExecutor() {
        return unpackExecutor;
    }

    public void setUnpackExecutor(Executor unpackExecutor) {
        this.unpackExecutor = unpackExecutor;
    }

    public OnMessageListener getMessageListener() {
        return onMessageListener;
    }

    public void setMessageListener(OnMessageListener onMessageListener) {
        this.onMessageListener = onMessageListener;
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
