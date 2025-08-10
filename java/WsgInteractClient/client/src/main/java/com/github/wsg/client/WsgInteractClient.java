package com.github.wsg.client;
import org.java_websocket.drafts.Draft_6455;
import com.github.wsg.client.inner.BusPushInteractClient;
import com.github.wsg.client.inner.PushInteractClient;
import com.github.wsg.client.inner.AdminInteractClient;

import java.util.*;
import java.util.concurrent.Executor;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * admin 角色 接收发送消息wsg消息。
 * pusher角色 只发送消息给wsg，不接受wsg消息。
 * bus 角色，连接到路由消息总线, 用来路由消息到各个wsg网关
 * 其它提高： https://github.com/TooTallNate/Java-WebSocket/pull/1473
 *          自定义连接超时逻辑，在消息多压力大时有作用，关闭前检查队列是否有消息，允许一次pong丢失。
 * */
public class WsgInteractClient {
    private OnMessageListener onMessageListener;
    private Map<String, ConnConfig> adminMap;
    private Map<String, AdminInteractClient> adminClientMap;
    private Map<String, ConnConfig> pusherMap;
    private Map<String, PushInteractClient> pusherClientMap;
    private Map<String, ConnConfig> busPusherMap;
    private List<BusPushInteractClient> busClients;

    private int bizMessageExecutorNum;
    private List<Executor> bizMessageExecutor;

    public WsgInteractClient() {
        Draft_6455.useFastMask = true;
        this.adminMap = new HashMap<>();
        this.adminClientMap = new HashMap<>();
        this.pusherMap = new HashMap<>();
        this.pusherClientMap = new HashMap<>();
        this.busPusherMap = new HashMap<>();
        this.busClients = new ArrayList<>();
        this.bizMessageExecutorNum = Math.max(Runtime.getRuntime().availableProcessors()*4, 64);
    }

    /**
     * add admin for manager receive message and receive message
     * */
    public void addWsgAdmin(ConnConfig connConfig) {
        if (adminMap.containsKey(connConfig.getTargetId())) {
            return;
        }
        if (connConfig.getTargetId() == null) {
            throw new IllegalArgumentException("admin connConfig must specific wsgId");
        }
        if (connConfig.getConnectServerIp() == null) {
            throw new IllegalArgumentException("admin connConfig must specific ip");
        }
        String query = connConfig.getConnectServerUri().getQuery();
        if (!query.contains("role=admin")) {
            throw new IllegalArgumentException("admin uri must contains role=admin parameter");
        }
        connConfig.addHttpHeader(ProtocolConstant.AGENT_NAME, ProtocolConstant.ADMIN_CLIENT_AGENT_VALUE);
        adminMap.put(connConfig.getTargetId(), connConfig);
    }

    /**
     *  add push cluster for sending message to others wsg
     * */
    public void addWsgPusher(ConnConfig connConfig) {
        if (pusherMap.containsKey(connConfig.getTargetId())) {
            return;
        }
        if (connConfig.getTargetId() == null) {
            throw new IllegalArgumentException("pusher connConfig must specific wsgId");
        }
        if (connConfig.getConnectServerIp() == null) {
            throw new IllegalArgumentException("pusher connConfig must specific ip");
        }
        String query =connConfig.getConnectServerUri().getQuery();
        if (!query.contains("role=pusher")) {
            throw new IllegalArgumentException("push uri must contains role=pusher parameter");
        }
        connConfig.addHttpHeader(ProtocolConstant.AGENT_NAME, ProtocolConstant.PUSHER_CLIENT_AGENT_VALUE);
        pusherMap.put(connConfig.getTargetId(), connConfig);
    }

    /**
     *  add bus push for sending message to others wsgbus
     * */
    public void addWsgBusPusher(ConnConfig connConfig) {
        if (busPusherMap.containsKey(connConfig.getTargetId())) {
            return;
        }
        if (connConfig.getTargetId() == null) {
            throw new IllegalArgumentException("pusher connConfig must specific wsgId");
        }
        if (connConfig.getConnectServerIp() == null) {
            throw new IllegalArgumentException("pusher connConfig must specific ip");
        }
        String query = connConfig.getConnectServerUri().getQuery();
        if (!query.contains("role=pusher")) {
            throw new IllegalArgumentException("push uri must contains role=pusher parameter");
        }
        connConfig.addHttpHeader(ProtocolConstant.AGENT_NAME, ProtocolConstant.BUS_PUSHER_CLIENT_AGENT_VALUE);
        busPusherMap.put(connConfig.getTargetId(), connConfig);
    }


    public void connect() {
        if (adminMap.isEmpty()
            && pusherMap.isEmpty()
            && busPusherMap.isEmpty()) {
            throw new IllegalStateException("WsgService please config admin or pusher");
        }

        //connect wsg admin client
        if (!adminMap.isEmpty()) {
            if (bizMessageExecutor != null) {
                throw new IllegalStateException("WsgService has been init");
            }
            bizMessageExecutor = new ArrayList<>();
            for(int i = 0; i< bizMessageExecutorNum; i++) {
                bizMessageExecutor.add(Executors.newSingleThreadExecutor());
            }
            //connect wsg admin client
            Set<Map.Entry<String, ConnConfig>> adminEntries =  adminMap.entrySet();
            for(Map.Entry<String, ConnConfig> adminEntry : adminEntries) {
                AdminInteractClient adminInteractClient = new AdminInteractClient(adminEntry.getValue());
                adminInteractClient.setMessageListener(onMessageListener);
                adminInteractClient.setBizMessageExecutor(bizMessageExecutor);
                adminInteractClient.connect();
                adminClientMap.put(adminEntry.getKey(), adminInteractClient);
            }
        }

        //connect wsg push client
        Set<Map.Entry<String, ConnConfig>> pushEntries =  pusherMap.entrySet();
        for(Map.Entry<String, ConnConfig> pushEntry : pushEntries) {
            if (adminMap.containsKey(pushEntry.getKey())) {
                //admin 已有连接，无需pusher再连接。
                return;
            }
            PushInteractClient pushInteractClient = new PushInteractClient(pushEntry.getValue());
            pushInteractClient.connect();
            pusherClientMap.put(pushEntry.getKey(), pushInteractClient);
        }

        //connect wsgbus push client
        Set<Map.Entry<String, ConnConfig>> busEntries =  busPusherMap.entrySet();
        for(Map.Entry<String, ConnConfig> busEntry : busEntries) {
            BusPushInteractClient busPushInteractClient = new BusPushInteractClient(busEntry.getValue());
            busPushInteractClient.connect();
            busClients.add(busPushInteractClient);
        }
    }

    public void shutDown() {
        Set<Map.Entry<String, AdminInteractClient>> adminClientEntries =  adminClientMap.entrySet();
        for(Map.Entry<String,  AdminInteractClient> adminClientEntry : adminClientEntries) {
            AdminInteractClient pushInteractClient = adminClientEntry.getValue();
            pushInteractClient.shutDown();
        }
        Set<Map.Entry<String, PushInteractClient>> pushClientEntries =  pusherClientMap.entrySet();
        for(Map.Entry<String, PushInteractClient> pushClientEntry : pushClientEntries) {
            PushInteractClient pushInteractClient = pushClientEntry.getValue();
            pushInteractClient.shutDown();
        }
        for (BusPushInteractClient busPushInteractClient : busClients) {
            busPushInteractClient.shutDown();
        }
        if (bizMessageExecutor != null) {
            for(Executor executor : bizMessageExecutor) {
                if (executor instanceof ExecutorService) {
                    ((ExecutorService) executor).shutdown();
                }
            }
        }
    }

    public void sendTextMessage(String wsgId, String connId, String message) {
        if (connId == null || wsgId == null) {
            throw new IllegalArgumentException(wsgId + " connId " + connId + " can't be null");
        }
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        if (!busClients.isEmpty()) {
            int index = Math.abs(connId.hashCode())% busClients.size();
            BusPushInteractClient busPushInteractClient = busClients.get(index);
            busPushInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public void sendBinaryMessage(String wsgId, String connId, byte[] message) {
        if (connId == null || wsgId == null) {
            throw new IllegalArgumentException(wsgId + " connId " + connId + " can't be null");
        }
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        if (!busClients.isEmpty()) {
            int index = Math.abs(connId.hashCode())% busClients.size();
            BusPushInteractClient busPushInteractClient = busClients.get(index);
            busPushInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public void closeWsgClientConn(String wsgId, String connId, String reason) {
        if (connId == null || wsgId == null) {
            throw new IllegalArgumentException(wsgId + " connId " + connId + " can't be null");
        }
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        if (!busClients.isEmpty()) {
            int index = Math.abs(connId.hashCode()) % busClients.size();
            BusPushInteractClient busPushInteractClient = busClients.get(index);
            busPushInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public OnMessageListener getMessageListener() {
        return onMessageListener;
    }

    public void setMessageListener(OnMessageListener onMessageListener) {
        this.onMessageListener = onMessageListener;
    }

    public int getBizMessageExecutorNum() {
        return bizMessageExecutorNum;
    }

    public void setBizMessageExecutorNum(int bizMessageExecutorNum) {
        this.bizMessageExecutorNum = bizMessageExecutorNum;
    }


    public Map<String, PushInteractClient> getPusherClientMap() {
        return pusherClientMap;
    }

    public Map<String, AdminInteractClient> getAdminClientMap() {
        return adminClientMap;
    }

    public Map<String, ConnConfig> getAdminMap() {
        return adminMap;
    }

    public Map<String, ConnConfig> getPusherMap() {
        return pusherMap;
    }

    public List<Executor> getBizMessageExecutor() {
        return bizMessageExecutor;
    }
}
