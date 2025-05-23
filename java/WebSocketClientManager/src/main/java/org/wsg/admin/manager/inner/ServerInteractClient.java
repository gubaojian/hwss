package org.wsg.admin.manager.inner;

import com.alibaba.fastjson2.JSON;
import org.java_websocket.WebSocket;
import org.java_websocket.WebSocketImpl;
import org.wsg.admin.manager.MessageListener;
import org.wsg.admin.manager.ProtocolKeys;
import org.wsg.admin.manager.ProtocolValues;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import org.java_websocket.util.Charsetfunctions;

import java.net.URI;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;
/**
 * 用json格式进行交互，但以二进制形式发送，二进制可以兼容文本，但跳过了编解码效率。
 * 二进制和文本都行，用二进制兼容文本，提升效率。实现端两种方式都支持
 * */
public class ServerInteractClient extends WebSocketClient {
    private Executor unpackExecutor; //
    private List<Executor> bizHandleExecutor;
    private Executor packExecutor;
    private volatile MessageListener messageListener;
    private volatile Timer timer;
    private volatile LinkedList<String> cacheQueue;
    private volatile int cacheQueueSize = 0;
    private volatile boolean isShutdown = false;
    //消息多时，60秒内，pong来不及响应时把message回应当做pong
    private int receiveMessageAsPongCount = 0;

    public ServerInteractClient(URI serverUri) {
        super(serverUri);
        //7-10万左右，已经满足要求。如果业务场景，需要更大并发，可增加个数。能达到20万年左右。
        //单线程处理消息暂时保证有序性, 如果需要并行执行消息处理，业务可创建自己线程池,根据connId负载均衡,
        this.unpackExecutor =  Executors.newSingleThreadExecutor();
        //发送尽量保证同一个connId的消息，发送的有序性.
        // 如果效率优先可增加线程池处理数量。或者connId进行线程池绑定，增加效率处理。
        // 如果server push场景，可增加处理数量。把有序性要求降低一些。
        this.packExecutor = Executors.newSingleThreadExecutor();
        this.cacheQueue = new LinkedList<>();
        this.cacheQueueSize = 0;
    }



    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        synchronized (cacheQueue) {
            for(String packMessage : cacheQueue) {
                sendJSONMessageAsBinary(packMessage);
            }
            cacheQueue.clear();
            cacheQueueSize = 0;
        }
    }

    @Override
    public void onMessage(String packMessage) {
        markReceiveMessageAsPong();
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    Map<String, Object> source = JSON.parseObject(packMessage);
                    String action = (String)source.get(ProtocolKeys.ACTION);
                    String message = (String) source.get(ProtocolKeys.MSG);
                    if (ProtocolValues.ACTION_TEXT_MESSAGE.equals(action)) {
                       handleTextMessageOnBizExecutor(message, source);
                    } else if (ProtocolValues.ACTION_BINARY_MESSAGE.equals(action)) {
                        byte[] binaryMessage = Base64.getDecoder().decode(message.getBytes(StandardCharsets.UTF_8));
                        handleBinaryMessageOnBizExecutor(binaryMessage, source);
                    }
                }
            }
        });
    }
    @Override
    public void onMessage(ByteBuffer bytes) {
        markReceiveMessageAsPong();
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    String packMessage = StandardCharsets.UTF_8.decode(bytes).toString();
                    Map<String, Object> source = JSON.parseObject(packMessage);
                    String action = (String)source.get(ProtocolKeys.ACTION);
                    String message = (String) source.get(ProtocolKeys.MSG);
                    if (ProtocolValues.ACTION_TEXT_MESSAGE.equals(action)) {
                        handleTextMessageOnBizExecutor(message, source);
                    } else if (ProtocolValues.ACTION_BINARY_MESSAGE.equals(action)) {
                        byte[] binaryMessage = Base64.getDecoder().decode(message.getBytes(StandardCharsets.UTF_8));
                        if (messageListener != null) {
                            messageListener.onBinaryMessage(binaryMessage, source);
                        }
                    }
                }
            }
        });
    }

    private void markReceiveMessageAsPong() {
        if (receiveMessageAsPongCount > 128) {
            WebSocket engine = getConnection();
            if (engine instanceof WebSocketImpl) {
                ((WebSocketImpl) engine).updateLastPong();
            }
            receiveMessageAsPongCount = 0;
        }
        receiveMessageAsPongCount++;
    }

    @Override
    public void onClose(int i, String s, boolean b) {
        System.out.println("connection server close "  + s);
        if (!isShutdown) {
            connectLatter();
        }
    }

    @Override
    public void onError(Exception e) {
        System.out.println("connection server onError "  + e);
        if (!isShutdown) {
            connectLatter();
        }
    }

    /**
     * 保证消息的有序性
     * */
    private void handleTextMessageOnBizExecutor(String message, Map<String,Object> source) {
        if (bizHandleExecutor == null || bizHandleExecutor.isEmpty()) {
            if (messageListener != null) {
                messageListener.onTextMessage(message, source);
            }
            return;
        }
        String connId = (String) source.get(ProtocolKeys.CONNID);
        int index = connId.hashCode()%bizHandleExecutor.size();
        Executor executor = bizHandleExecutor.get(index);
        executor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    if (messageListener != null) {
                        messageListener.onTextMessage(message, source);
                    }
                }
            }
        });
    }

    /**
     * 保证消息的有序性
     * */
    private void handleBinaryMessageOnBizExecutor(byte[] binaryMessage, Map<String,Object> source) {
        if (bizHandleExecutor == null || bizHandleExecutor.isEmpty()) {
            if (messageListener != null) {
                messageListener.onBinaryMessage(binaryMessage, source);
            }
            return;
        }
        String connId = (String) source.get(ProtocolKeys.CONNID);
        int index = connId.hashCode()%bizHandleExecutor.size();
        Executor executor = bizHandleExecutor.get(index);
        executor.execute(new Runnable() {
            @Override
            public void run() {
                if (!isShutdown()) {
                    if (messageListener != null) {
                        messageListener.onBinaryMessage(binaryMessage, source);
                    }
                }
            }
        });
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
        if (packExecutor instanceof ExecutorService) {
            ((ExecutorService) packExecutor).shutdown();
        }
        if (bizHandleExecutor != null) {
            for(Executor executor : bizHandleExecutor) {
                if (executor instanceof  ExecutorService) {
                    ((ExecutorService) executor).shutdown();
                }
            }
        }
    }

    public void shutDown() {
        isShutdown = true;
        messageListener = null;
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
                cacheQueueSize++;
                while (cacheQueueSize > 1024*512) {
                    cacheQueue.pop();
                    cacheQueueSize--;
                }
            }
        }
    }

    public void initBizHandleExecutor(int bizHandleExecutorNum) {
        if (bizHandleExecutor != null) {
            throw new IllegalStateException("BizHandleExecutor has been init");
        }
        bizHandleExecutor = new ArrayList<>();
        for(int i=0; i<bizHandleExecutorNum; i++) {
            bizHandleExecutor.add(Executors.newSingleThreadExecutor());
        }
    }
    /**
     * Draft_6455 createFrame Code, Skip Valid UTF8
     * */
    private void sendJSONMessageAsBinary(String utf8Message) {
        send(Charsetfunctions.utf8Bytes(utf8Message));
    }


    public Executor getUnpackExecutor() {
        return unpackExecutor;
    }

    public void setUnpackExecutor(Executor unpackExecutor) {
        this.unpackExecutor = unpackExecutor;
    }

    public MessageListener getMessageListener() {
        return messageListener;
    }

    public void setMessageListener(MessageListener messageListener) {
        this.messageListener = messageListener;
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
