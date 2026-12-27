FROM mcr.microsoft.com/dotnet/runtime:10.0
WORKDIR /serwer
COPY GothicSerwer.dll GothicSerwer.runtimeconfig.json GothicSerwer.deps.json ./
ENV SERWER_DANE=/dane
VOLUME /dane
EXPOSE 47512/tcp
ENTRYPOINT ["dotnet", "GothicSerwer.dll"]
