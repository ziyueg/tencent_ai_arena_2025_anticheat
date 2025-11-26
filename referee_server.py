#!/usr/bin/env python3
"""
Referee Server for Unitree Go2 Anti-Cheat System
Receives MCF status reports and competition events via TCP
"""

import socket
import json
import threading
import time
from datetime import datetime
from collections import deque

class RefereeServer:
    def __init__(self, host='0.0.0.0', port=18888, max_history=1000):
        self.host = host
        self.port = port
        self.max_history = max_history
        
        self.server_socket = None
        self.running = False
        self.clients = []
        
        # Event history
        self.heartbeat_history = deque(maxlen=max_history)
        self.event_history = deque(maxlen=max_history)
        self.violation_history = deque(maxlen=max_history)
        
        # Statistics
        self.stats = {
            'heartbeats_received': 0,
            'events_received': 0,
            'violations_detected': 0,
            'connection_count': 0
        }
        
    def start(self):
        """Start the referee server"""
        print(f"[{self._timestamp()}] 🏁 Starting Referee Server...")
        print(f"[{self._timestamp()}] Listening on {self.host}:{self.port}")
        
        self.server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.server_socket.bind((self.host, self.port))
        self.server_socket.listen(5)
        
        self.running = True
        print(f"[{self._timestamp()}] ✅ Server started, waiting for connections...")
        print()
        
        try:
            while self.running:
                try:
                    self.server_socket.settimeout(1.0)
                    client_socket, client_address = self.server_socket.accept()
                    
                    self.stats['connection_count'] += 1
                    print(f"[{self._timestamp()}] 📥 New connection from {client_address}")
                    
                    # Handle client in a new thread
                    client_thread = threading.Thread(
                        target=self._handle_client,
                        args=(client_socket, client_address),
                        daemon=True
                    )
                    client_thread.start()
                    
                except socket.timeout:
                    continue
                except Exception as e:
                    if self.running:
                        print(f"[{self._timestamp()}] ❌ Error accepting connection: {e}")
                    
        except KeyboardInterrupt:
            print(f"\n[{self._timestamp()}] Received shutdown signal")
        finally:
            self.stop()
    
    def stop(self):
        """Stop the referee server"""
        print(f"[{self._timestamp()}] Stopping server...")
        self.running = False
        
        if self.server_socket:
            self.server_socket.close()
        
        print(f"[{self._timestamp()}] Server stopped")
        self._print_statistics()
    
    def _handle_client(self, client_socket, client_address):
        """Handle a connected client"""
        buffer = ""
        
        try:
            while self.running:
                data = client_socket.recv(4096).decode('utf-8')
                if not data:
                    break
                
                buffer += data
                
                # Process complete JSON messages (newline-delimited)
                while '\n' in buffer:
                    line, buffer = buffer.split('\n', 1)
                    line = line.strip()
                    
                    if line:
                        self._process_message(line, client_address)
                        
        except Exception as e:
            print(f"[{self._timestamp()}] ⚠️  Connection error from {client_address}: {e}")
        finally:
            client_socket.close()
            print(f"[{self._timestamp()}] 📤 Connection closed: {client_address}")
    
    def _process_message(self, message, client_address):
        """Process a received message"""
        try:
            data = json.loads(message)
            msg_type = data.get('type', 'unknown')
            
            if msg_type == 'heartbeat':
                self._handle_heartbeat(data, client_address)
            elif msg_type == 'event':
                self._handle_event(data, client_address)
            elif msg_type == 'violation':
                self._handle_violation(data, client_address)
            else:
                print(f"[{self._timestamp()}] ❓ Unknown message type from {client_address}: {message}")
                
        except json.JSONDecodeError as e:
            print(f"[{self._timestamp()}] ❌ Invalid JSON from {client_address}: {e}")
            print(f"    Message: {message}")
    
    def _handle_heartbeat(self, data, client_address):
        """Handle heartbeat message"""
        self.stats['heartbeats_received'] += 1
        self.heartbeat_history.append({
            'timestamp': data.get('timestamp'),
            'mcf_status': data.get('mcf_status'),
            'competition_active': data.get('competition_active'),
            'client': str(client_address)
        })
        
        mcf_status = data.get('mcf_status', 'unknown')
        comp_active = data.get('competition_active', False)
        
        # Only print heartbeats if MCF is stopped or competition is active
        if mcf_status == 'stopped' or comp_active:
            status_icon = "⚠️ " if mcf_status == 'running' and comp_active else "✅"
            comp_str = " [COMPETITION ACTIVE]" if comp_active else ""
            print(f"[{data.get('timestamp')}] {status_icon} Heartbeat: MCF={mcf_status}{comp_str}")
    
    def _handle_event(self, data, client_address):
        """Handle competition event"""
        self.stats['events_received'] += 1
        self.event_history.append({
            'timestamp': data.get('timestamp'),
            'event_type': data.get('event_type'),
            'description': data.get('description'),
            'mcf_status': data.get('mcf_status'),
            'competition_active': data.get('competition_active'),
            'client': str(client_address)
        })
        
        event_type = data.get('event_type', 'unknown')
        description = data.get('description', '')
        
        if event_type == 'competition_start':
            print(f"\n{'='*60}")
            print(f"[{data.get('timestamp')}] 🏁 COMPETITION STARTED")
            print(f"    Description: {description}")
            print(f"{'='*60}\n")
        elif event_type == 'competition_end':
            print(f"\n{'='*60}")
            print(f"[{data.get('timestamp')}] 🏁 COMPETITION ENDED")
            print(f"    Description: {description}")
            print(f"{'='*60}\n")
        else:
            print(f"[{data.get('timestamp')}] 📋 Event: {event_type} - {description}")
    
    def _handle_violation(self, data, client_address):
        """Handle violation alert"""
        self.stats['violations_detected'] += 1
        self.violation_history.append({
            'timestamp': data.get('timestamp'),
            'description': data.get('description'),
            'severity': data.get('severity'),
            'client': str(client_address)
        })
        
        print(f"\n{'!'*60}")
        print(f"[{data.get('timestamp')}] ⚠️⚠️⚠️  VIOLATION DETECTED ⚠️⚠️⚠️")
        print(f"    Description: {data.get('description')}")
        print(f"    Severity: {data.get('severity', 'unknown').upper()}")
        print(f"    Source: {client_address}")
        print(f"{'!'*60}\n")
    
    def _print_statistics(self):
        """Print server statistics"""
        print(f"\n{'='*60}")
        print(f"Referee Server Statistics:")
        print(f"{'='*60}")
        print(f"  Total Connections:     {self.stats['connection_count']}")
        print(f"  Heartbeats Received:   {self.stats['heartbeats_received']}")
        print(f"  Events Received:       {self.stats['events_received']}")
        print(f"  Violations Detected:   {self.stats['violations_detected']}")
        print(f"{'='*60}\n")
    
    @staticmethod
    def _timestamp():
        """Get current timestamp"""
        return datetime.now().strftime("%H:%M:%S")


if __name__ == "__main__":
    import argparse
    
    parser = argparse.ArgumentParser(description='Referee Server for Go2 Anti-Cheat System')
    parser.add_argument('--host', default='0.0.0.0', help='Server host (default: 0.0.0.0)')
    parser.add_argument('--port', type=int, default=18888, help='Server port (default: 18888)')
    parser.add_argument('--max-history', type=int, default=1000, help='Maximum history entries (default: 1000)')
    
    args = parser.parse_args()
    
    server = RefereeServer(host=args.host, port=args.port, max_history=args.max_history)
    server.start()
