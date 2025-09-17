#!/bin/bash

PORT=$@

REQUEST=$'GET /headers HTTP/1.1\r
Header: Value\r\n\r\n'

printf "$REQUEST" | nc -N 127.0.0.1 $PORT
