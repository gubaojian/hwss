package org.hwss.admin.manager.inner;

import com.alibaba.fastjson2.JSON;
import org.hwss.admin.manager.MessageListener;
import org.hwss.admin.manager.ProtocolKeys;
import org.hwss.admin.manager.ProtocolValues;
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
    private Executor packExecutor;
    private volatile MessageListener messageListener;
    private volatile InteractConnectionListener interactConnectionListener;
    private volatile List<String> cacheQueue;
    private volatile boolean isWorkOk = true;

    public ServerInteractClient(URI serverUri) {
        super(serverUri);
        //7-10万左右，已经满足要求。如果业务场景，需要更大并发，可增加个数。能达到20万年左右。
        //单线程处理消息暂时保证有序性, 如果需要并行执行消息处理，业务可创建自己线程池,根据connId负载均衡,
        this.unpackExecutor =  Executors.newSingleThreadExecutor();
        //发送尽量保证同一个connId的消息，发送的有序性.
        // 如果效率优先可增加线程池处理数量。或者connId进行线程池绑定，增加效率处理。
        // 如果server push场景，可增加处理数量。把有序性要求降低一些。
        this.packExecutor = Executors.newSingleThreadExecutor();
        this.cacheQueue = new ArrayList<>();
    }



    @Override
    public void onOpen(ServerHandshake serverHandshake) {
        synchronized (cacheQueue) {
            for(String packMessage : cacheQueue) {
                sendJSONMessageAsBinary(packMessage);
            }
            cacheQueue.clear();
        }
    }

    @Override
    public void onMessage(String packMessage) {
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (isWorkOk()) {
                    Map<String, Object> source = JSON.parseObject(packMessage);
                    String action = (String)source.get(ProtocolKeys.ACTION);
                    String message = (String) source.get(ProtocolKeys.MSG);
                    if (ProtocolValues.ACTION_TEXT_MESSAGE.equals(action)) {
                        if (messageListener != null) {
                            messageListener.onTextMessage(message, source);
                        }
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
    @Override
    public void onMessage(ByteBuffer bytes) {
        unpackExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (isWorkOk()) {
                    String packMessage = StandardCharsets.UTF_8.decode(bytes).toString();
                    Map<String, Object> source = JSON.parseObject(packMessage);
                    String action = (String)source.get(ProtocolKeys.ACTION);
                    String message = (String) source.get(ProtocolKeys.MSG);
                    if (ProtocolValues.ACTION_TEXT_MESSAGE.equals(action)) {
                        if (messageListener != null) {
                            messageListener.onTextMessage(message, source);
                        }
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





    @Override
    public void onClose(int i, String s, boolean b) {
        isWorkOk = false;
        shutExecutors();
        if (interactConnectionListener != null) {
            interactConnectionListener.onClose();
        }
    }

    @Override
    public void onError(Exception e) {
        isWorkOk = false;
        shutExecutors();
        if (interactConnectionListener != null) {
            interactConnectionListener.onClose();
        }
        close();
    }

    private void shutExecutors() {
        if (unpackExecutor instanceof ExecutorService) {
            ((ExecutorService) unpackExecutor).shutdown();
        }
        if (packExecutor instanceof ExecutorService) {
            ((ExecutorService) packExecutor).shutdown();
        }
    }

    public void shutDown() {
        isWorkOk = false;
        messageListener = null;
        interactConnectionListener = null;
        shutExecutors();
        close();
    }

    public void sendTextMessage(String hwssId, String connId, String message) {
        if (!isWorkOk()) {
            return;
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.MSG, message);
        source.put(ProtocolKeys.HWSSID, hwssId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_TEXT_MESSAGE);
        checkSource(source);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (isWorkOk()) {
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    public void sendBinaryMessage(String hwssId, String connId, byte[] message) {
        if (!isWorkOk()) {
            return;
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.HWSSID, hwssId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_BINARY_MESSAGE);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (isWorkOk()) {
                    String base64Message = Base64.getEncoder().encodeToString(message);
                    source.put(ProtocolKeys.MSG, base64Message);
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    public void closeClientWsConn(String hwssId, String connId, String reason) {
        if (!isWorkOk()) {
            return;
        }
        if (reason == null) {
            reason = " close ws by server";
        }
        Map<String,String> source = new HashMap<>();
        source.put(ProtocolKeys.CONNID, connId);
        source.put(ProtocolKeys.HWSSID, hwssId);
        source.put(ProtocolKeys.ACTION, ProtocolValues.ACTION_CLOSE);
        source.put(ProtocolKeys.MSG, reason);
        checkSource(source);
        packExecutor.execute(new Runnable() {
            @Override
            public void run() {
                if (isWorkOk()) {
                    String packMessage = JSON.toJSONString(source);
                    sendPackMessage(packMessage);
                }
            }
        });
    }

    private void checkSource(Map<String,String> source) {
        if (source.get(ProtocolKeys.HWSSID) == null) {
            throw new IllegalArgumentException("hwssId should be in source map");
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
                cacheQueue.add(packMessage);
                if (cacheQueue.size() > 1024*128) {
                    cacheQueue.clear();
                }
            }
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

    public InteractConnectionListener getConnectionListener() {
        return interactConnectionListener;
    }

    public void setConnectionListener(InteractConnectionListener interactConnectionListener) {
        this.interactConnectionListener = interactConnectionListener;
    }

    public boolean isWorkOk() {
        return isWorkOk;
    }

    public void setWorkOk(boolean workOk) {
        isWorkOk = workOk;
    }


    public Executor getPackExecutor() {
        return packExecutor;
    }

    public void setPackExecutor(Executor packExecutor) {
        this.packExecutor = packExecutor;
    }

    public List<String> getCacheQueue() {
        return cacheQueue;
    }

    public void setCacheQueue(List<String> cacheQueue) {
        this.cacheQueue = cacheQueue;
    }


}
