package com.github.wsg.client.message.domain;

import java.io.Serializable;

public class Message implements Serializable {

    private static final long serialVersionUID = 20250812214289333L;

    private String wsgId;
    private String connId;
    private String port;

    public String getWsgId() {
        return wsgId;
    }

    public void setWsgId(String wsgId) {
        this.wsgId = wsgId;
    }

    public String getPort() {
        return port;
    }

    public void setPort(String port) {
        this.port = port;
    }

    public String getConnId() {
        return connId;
    }

    public void setConnId(String connId) {
        this.connId = connId;
    }

    public void checkValid() {
        if (wsgId == null) {
            throw new IllegalArgumentException(toString() + " wsgId  " + " can't be null");
        }
        if (connId == null) {
            throw new IllegalArgumentException(toString() + " connId  " + " can't be null");
        }
        if (port == null) {
            throw new IllegalArgumentException(toString() + " port " + " can't be null");
        }
    }

    @Override
    public String toString() {
        return "Message{" +
                "wsgId='" + wsgId + '\'' +
                ", connId='" + connId + '\'' +
                ", port='" + port + '\'' +
                '}';
    }
}
