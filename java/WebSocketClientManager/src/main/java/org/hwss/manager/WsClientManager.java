package org.hwss.manager;

import org.hwss.manager.inner.InteractConnectionListener;
import org.hwss.manager.inner.ServerInteractClient;

import java.net.URI;
import java.util.Timer;
import java.util.TimerTask;
import java.util.concurrent.*;

public class WsClientManager {
    private URI serverUri;
    private MessageListener messageListener;
    private ServerInteractClient serverInteractClient;
    private volatile boolean shutDown = false;
    public WsClientManager(URI serverUri){
        this.serverUri = serverUri;
        this.serverInteractClient = new ServerInteractClient(serverUri);
    }


    public void connect() {
        if (serverInteractClient == null) {
            serverInteractClient = new ServerInteractClient(serverUri);
        }
        serverInteractClient.setMessageListener(messageListener);
        serverInteractClient.setConnectionListener(new InteractConnectionListener() {
            @Override
            public void onClose() {
                serverInteractClient.setConnectionListener(null);
                if (shutDown) {
                    return;
                }
                Timer timer = new Timer();
                timer.schedule(new TimerTask() {
                    @Override
                    public void run() {
                        Executor senderExecutor = serverInteractClient.getSenderExecutor();
                        if (senderExecutor instanceof ExecutorService) {
                            ((ExecutorService) senderExecutor).shutdown();
                        }
                        serverInteractClient = null;
                        connect();
                    }
                }, (30 + ((int)(Math.random()*30)))*1000);
            }
        });
        serverInteractClient.setConnectionLostTimeout(120);
        serverInteractClient.connect();
    }

    public void shutDown() {
        shutDown = true;
        serverInteractClient.shutDown();
    }

    public void sendTextMessage(String hwssId, String connId, String message) {
        if (serverInteractClient != null) {
            serverInteractClient.sendTextMessage(hwssId, connId, message);
        }
    }

    public void sendBinaryMessage(String hwssId, String connId, byte[] message) {
        if (serverInteractClient != null) {
            serverInteractClient.sendBinaryMessage(hwssId, connId, message);
        }
    }

    public void closeClientWsConn(String hwssId, String connId, String reason) {
        if (serverInteractClient != null) {
            serverInteractClient.closeClientWsConn(hwssId, connId, reason);
        }
    }

    public MessageListener getMessageListener() {
        return messageListener;
    }

    public void setMessageListener(MessageListener messageListener) {
        this.messageListener = messageListener;
    }

    public ServerInteractClient getServerInteractClient() {
        return serverInteractClient;
    }
}
