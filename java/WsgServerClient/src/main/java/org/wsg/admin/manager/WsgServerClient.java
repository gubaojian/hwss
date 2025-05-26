package org.wsg.admin.manager;
import org.wsg.admin.manager.inner.PushInteractClient;
import org.wsg.admin.manager.inner.ServerInteractClient;

import java.net.URI;
import java.util.HashMap;
import java.util.Map;
import java.util.Set;

/**
 * server 角色 接收发送消息wsg消息。
 * pusher角色 只发送消息给wsg，不接受wsg消息。
 * bus 角色，连接到路由消息总线
 * */
public class WsgServerClient {
    private String  wsgId;
    private URI serverUri;
    private MessageListener messageListener;
    private volatile ServerInteractClient serverInteractClient;
    private Map<String, URI> pusherMap;
    private Map<String, PushInteractClient> pusherClientMap;
    private int bizHandleExecutorNum;

    /**
     * 直接连hub，流量暂时不经过wsg绕，集群规模大时无效流量多,这样效率更高效。
     * 直接hub直连连接，wsg专注一点。这样更网络路由高效。
     * enableWsgRouteToHub。
     * */
    @Deprecated
    private boolean wsgSupportRouter = false;

    public WsgServerClient(String wsgId, URI serverUri){
        String query = serverUri.getQuery();
        if (!query.contains("role=server")) {
            throw new IllegalArgumentException("server uri must contains role=server parameter");
        }
        this.wsgId = wsgId;
        this.serverUri = serverUri;
        this.pusherMap = new HashMap<>();
        this.pusherClientMap = new HashMap<>();
        this.serverInteractClient = new ServerInteractClient(serverUri);
        this.bizHandleExecutorNum = Math.max(Runtime.getRuntime().availableProcessors()*4, 128);
    }

    /**
     *  add push cluster for sending message to others wsg
     * */
    public void addPushCluster(String wsgId, URI pushUri){
        if (this.wsgId != null && this.wsgId.equals(wsgId)) {
            //server 已有连接，无需pusher再连接。
            return;
        }
        String query = pushUri.getQuery();
        if (!query.contains("role=pusher")) {
            throw new IllegalArgumentException("push uri must contains role=pusher parameter");
        }
        pusherMap.put(wsgId, pushUri);
    }


    public void connect() {
        serverInteractClient.initBizHandleExecutor(bizHandleExecutorNum);
        serverInteractClient.setMessageListener(messageListener);
        serverInteractClient.connect();
        //connect push client
        Set<Map.Entry<String, URI>> pushEntries =  pusherMap.entrySet();
        for(Map.Entry<String, URI> pushEntry : pushEntries) {
            PushInteractClient pushInteractClient = new PushInteractClient(pushEntry.getValue());
            pushInteractClient.connect();
            pusherClientMap.put(pushEntry.getKey(), pushInteractClient);
        }
    }

    public void shutDown() {
        serverInteractClient.shutDown();
        Set<Map.Entry<String, PushInteractClient>> pushClientEntries =  pusherClientMap.entrySet();
        for(Map.Entry<String, PushInteractClient> pushClientEntry : pushClientEntries) {
            PushInteractClient pushInteractClient = pushClientEntry.getValue();
            pushInteractClient.shutDown();
        }
    }

    public void sendTextMessage(String wsgId, String connId, String message) {
        if (this.wsgId != null && this.wsgId.equals(wsgId)) {
            serverInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }
        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }
        if (wsgSupportRouter) {
            serverInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }
        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config pusher or router。");
    }

    public void sendBinaryMessage(String wsgId, String connId, byte[] message) {
        if (this.wsgId != null && this.wsgId.equals(wsgId)) {
            serverInteractClient.sendBinaryMessage(wsgId, connId, message);
            return;
        }
        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendBinaryMessage(wsgId, connId, message);
            return;
        }
        if (wsgSupportRouter) {
            //FIXME LOAD LOAD BANCE
            serverInteractClient.sendBinaryMessage(wsgId, connId, message);
            return;
        }
        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config pusher or router。");
    }

    public void closeWsgClientConn(String wsgId, String connId, String reason) {
        if (this.wsgId != null && this.wsgId.equals(wsgId)) {
            serverInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }
        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }
        if (wsgSupportRouter) {
            serverInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }
        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config pusher or router。");
    }

    public MessageListener getMessageListener() {
        return messageListener;
    }

    public void setMessageListener(MessageListener messageListener) {
        this.messageListener = messageListener;
    }

    public int getBizHandleExecutorNum() {
        return bizHandleExecutorNum;
    }

    public void setBizHandleExecutorNum(int bizHandleExecutorNum) {
        this.bizHandleExecutorNum = bizHandleExecutorNum;
    }

    public ServerInteractClient getServerInteractClient() {
        return serverInteractClient;
    }

    @Deprecated
    public boolean isWsgSupportRouter() {
        return wsgSupportRouter;
    }

    @Deprecated
    public void setWsgSupportRouter(boolean wsgSupportRouter) {
        this.wsgSupportRouter = wsgSupportRouter;
    }
}
